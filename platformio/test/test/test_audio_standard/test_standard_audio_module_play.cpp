#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

#include "StandardAudioModuleTestFixture.h"
#include "TestableStandardAudioModule.h"

struct SampleProcessCall {
  size_t br;
  int bytesLeftToPlay;
  int bytesPlayed;
  uint8_t volume;
  uint8_t channels;
};

// Audio play task tests (runAudioTaskIteration / playAudio)
class StandardAudioModulePlayTest : public StandardAudioModuleTestBase {
protected:
  static constexpr uint8_t kDefaultSinkVolume = 5;

  void SetUp() override {
    StandardAudioModuleTestBase::SetUp();

    ON_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
        .WillByDefault([this](
                           uint8_t* inBuf,
                           size_t br,
                           int bytesLeftToPlay,
                           int bytesPlayed,
                           uint8_t volume,
                           uint8_t channels) {
          (void)inBuf;
          sampleCalls.push_back(SampleProcessCall{br, bytesLeftToPlay, bytesPlayed, volume, channels});
          pendingPcmWrite = true;
        });

    ON_CALL(mockOutput, write(::testing::_, ::testing::_))
        .WillByDefault([this](const uint8_t* data, size_t size) {
          size_t currentCall = totalWriteCalls++;
          if (failWriteCallIndex.has_value() && currentCall == *failWriteCallIndex) {
            pendingPcmWrite = false;
            return false;
          }
          if (std::strcmp(module->getPlayState(), "STARTING") == 0) {
            EXPECT_EQ(size, config.bufSize);
            startupZeroCalls++;
          } else if (pendingPcmWrite) {
            actualPcm.insert(actualPcm.end(), data, data + size);
            pendingPcmWrite = false;
          } else {
            EXPECT_EQ(size, config.bufSize);
            pendingZeroWrites++;
          }
          return true;
        });

    ON_CALL(mockOutput, disable()).WillByDefault([this]() {
      shutdownZeroCalls += pendingZeroWrites;
      pendingZeroWrites = 0;
    });

    module = std::make_unique<TestableStandardAudioModule>(
        config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
    module->addDecoder(mockDecoder);

    module->setOnPlayAudioLoop([this](size_t iteration) {
      if (pendingZeroWrites > 0) {
        underrunZeroCalls += pendingZeroWrites;
        pendingZeroWrites = 0;
      }
      if (userPlayAudioLoopCallback) {
        userPlayAudioLoopCallback(iteration);
      }
    });
  }

  void useWavStyleDecoder(size_t headerSize = 44, uint32_t sampleRate = 44100, uint8_t channels = 2) {
    size_t blockAlign = channels * 2;
    ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".wav"));
    ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(sampleRate * blockAlign));

    headerConsumed = false;
    ON_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
        .WillByDefault([this, headerSize, sampleRate, channels, blockAlign](
                           const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
          DecodeResult res{};
          if (!headerConsumed) {
            EXPECT_GE(inSize, headerSize);
            headerConsumed = true;
            res.consumed += headerSize;
          }

          const uint8_t* pcmIn = in + res.consumed;
          size_t pcmInSize = inSize - res.consumed;
          size_t maxToProcess = std::min(pcmInSize, pcmMaxSize);
          size_t bytesToProcess = (maxToProcess / blockAlign) * blockAlign;
          std::memcpy(pcmOut, pcmIn, bytesToProcess);
          res.consumed += bytesToProcess;
          res.pcmBytes = bytesToProcess;
          res.format.sampleRate = sampleRate;
          res.format.channels = channels;
          res.format.byteRate = sampleRate * blockAlign;
          return res;
        });
  }

  void useMp3StyleDecoder(
      size_t frameInputBytes = 400,
      size_t expansionFactor = 10,
      uint32_t sampleRate = 44100,
      uint8_t channels = 2) {
    ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".mp3"));
    ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(16000));

    ON_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
        .WillByDefault([frameInputBytes, expansionFactor, sampleRate, channels](
                           const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
          DecodeResult res{};
          size_t maxInput = std::min(inSize, std::min(frameInputBytes, pcmMaxSize / expansionFactor));
          size_t pcmBytes = maxInput * expansionFactor;
          for (size_t i = 0; i < pcmBytes; i++) {
            pcmOut[i] = in[i / expansionFactor];
          }
          res.consumed = maxInput;
          res.pcmBytes = pcmBytes;
          res.format.sampleRate = sampleRate;
          res.format.channels = channels;
          res.format.byteRate = 16000;
          return res;
        });
  }

  void preparePlayback(
      const char* path,
      bool isHost,
      const std::vector<uint8_t>& initialBufferData,
      BufferState writeState,
      int sinkIndex = 0,
      uint64_t playStartTime = 0) {
    if (!isSetupDone) {
      module->setup();
      isSetupDone = true;
    }
    if (isHost) {
      module->playHost(path, sinkIndex, playStartTime);
    } else {
      module->playFile(path, sinkIndex, playStartTime);
    }
    module->loop();
    if (!initialBufferData.empty()) {
      module->ringBuffer().write(initialBufferData.data(), initialBufferData.size(), 100);
    }
    module->setBufferWriteState(writeState);
  }

  void setPlayLoopHook(TestableStandardAudioModule::LoopHook cb) {
    userPlayAudioLoopCallback = std::move(cb);
  }

  void failOutputWriteAtCall(size_t callIndex) {
    failWriteCallIndex = callIndex;
  }

  std::unique_ptr<TestableStandardAudioModule> module;
  std::vector<SampleProcessCall> sampleCalls;
  std::vector<uint8_t> actualPcm;
  size_t startupZeroCalls = 0;
  size_t underrunZeroCalls = 0;
  size_t shutdownZeroCalls = 0;
  bool headerConsumed = false;

private:
  bool isSetupDone = false;
  bool pendingPcmWrite = false;
  size_t pendingZeroWrites = 0;
  size_t totalWriteCalls = 0;
  std::optional<size_t> failWriteCallIndex;
  TestableStandardAudioModule::LoopHook userPlayAudioLoopCallback;
};

TEST_P(StandardAudioModulePlayTest, PlayCompletedDownloadInRingBuffer_SkipsWavHeaderAndPlaysAllPcmBytes) {
  constexpr size_t kWavHeaderSize = 44;
  size_t pcmSize = config.bufSize + 2048;

  std::vector<uint8_t> fileData(kWavHeaderSize + pcmSize, 0xA0);
  std::vector<uint8_t> expectedPcm(pcmSize);
  for (size_t i = 0; i < pcmSize; i++) {
    expectedPcm[i] = static_cast<uint8_t>((i * 17 + 3) & 0xFF);
    fileData[kWavHeaderSize + i] = expectedPcm[i];
  }

  useWavStyleDecoder(kWavHeaderSize, 44100, 2);
  preparePlayback("/test.wav", false, fileData, BufferState::STOPPED);

  EXPECT_CALL(mockDecoder, begin(::testing::_)).Times(1);
  EXPECT_CALL(mockOutput, updateConfig(44100, 2)).Times(1);
  EXPECT_CALL(mockSampleProcessor, setMaxFade(16384)).Times(1);

  module->runAudioIteration();

  EXPECT_TRUE(headerConsumed);
  EXPECT_EQ(startupZeroCalls, 4U);
  EXPECT_EQ(underrunZeroCalls, 0U);
  EXPECT_EQ(shutdownZeroCalls, 8U);
  EXPECT_EQ(actualPcm, expectedPcm);

  int expectedBytesPlayed = 0;
  for (const auto& call : sampleCalls) {
    EXPECT_EQ(call.bytesLeftToPlay, -1);
    EXPECT_EQ(call.bytesPlayed, expectedBytesPlayed);
    EXPECT_EQ(call.volume, kDefaultSinkVolume);
    EXPECT_EQ(call.channels, 2);
    expectedBytesPlayed += static_cast<int>(call.br);
  }
  EXPECT_EQ(expectedBytesPlayed, static_cast<int>(pcmSize));
  EXPECT_EQ(module->getBufferUsed(), 0);
  EXPECT_STREQ(module->getPlayState(), "STOPPED");
  EXPECT_EQ(module->getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, ContinuousMp3StreamWith10xDecodeExpansion_StopsAfterFadeOutOnRequestStop) {
  constexpr size_t kMp3FrameInputBytes = 400;
  constexpr size_t kExpansionFactor = 10;
  constexpr size_t kPcmBytesPerDecode = kMp3FrameInputBytes * kExpansionFactor;
  constexpr size_t kStopAtIteration = 5;

  useMp3StyleDecoder(kMp3FrameInputBytes, kExpansionFactor, 44100, 2);

  std::vector<uint8_t> fillChunk(config.ringBufSize, 0x5A);
  preparePlayback("http://stream.example.com/live.mp3", true, fillChunk, BufferState::PROCESSING);

  setPlayLoopHook([this, &fillChunk, kStopAtIteration](size_t iteration) {
    size_t freeSpace = module->ringBuffer().getFreeSize();
    if (freeSpace > 0) {
      module->ringBuffer().write(fillChunk.data(), freeSpace, 100);
    }
    if (iteration == kStopAtIteration) {
      module->stop();
    }
  });

  EXPECT_CALL(mockDecoder, begin(::testing::_)).Times(1);
  EXPECT_CALL(mockOutput, updateConfig(44100, 2)).Times(1);
  EXPECT_CALL(mockSampleProcessor, setMaxFade(16384)).Times(1);

  module->runAudioIteration();

  std::vector<int> expectedBytesLeft = {-1, -1, -1, -1, -1, -1, 16384, 12384, 8384, 4384, 384};
  ASSERT_EQ(sampleCalls.size(), expectedBytesLeft.size());
  for (size_t i = 0; i < sampleCalls.size(); i++) {
    EXPECT_EQ(sampleCalls[i].br, kPcmBytesPerDecode);
    EXPECT_EQ(sampleCalls[i].bytesLeftToPlay, expectedBytesLeft[i]);
    EXPECT_EQ(sampleCalls[i].bytesPlayed, static_cast<int>(i * kPcmBytesPerDecode));
  }

  EXPECT_EQ(startupZeroCalls, 4U);
  EXPECT_EQ(underrunZeroCalls, 0U);
  EXPECT_EQ(shutdownZeroCalls, 8U);
  EXPECT_EQ(module->getBufferUsed(), static_cast<int>(config.ringBufSize));
  EXPECT_STREQ(module->getPlayState(), "STOPPED");
  EXPECT_EQ(module->getBufferReadState(), BufferState::STOPPED);
}

INSTANTIATE_TEST_SUITE_P(
    AudioConfigs,
    StandardAudioModulePlayTest,
    ::testing::Values(kNoPsramParam, kWithPsramParam),
    audioConfigParamName);
