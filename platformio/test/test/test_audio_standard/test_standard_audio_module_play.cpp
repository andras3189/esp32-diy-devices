#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "StandardAudioModuleTestFixture.h"
#include "TestableStandardAudioModule.h"

// Audio play task tests (runAudioTaskIteration / playAudio)
class StandardAudioModulePlayTest : public StandardAudioModuleTestBase {};

TEST_P(StandardAudioModulePlayTest, PlayCompletedDownloadInRingBuffer_SkipsWavHeaderAndPlaysAllPcmBytes) {
  constexpr size_t kWavHeaderSize = 44;
  constexpr uint32_t kWavSampleRate = 44100;
  constexpr uint8_t kWavChannels = 2;
  constexpr size_t kBlockAlign = 4; // 16-bit * 2 channels
  constexpr uint8_t kDefaultSinkVolume = 5;

  // Fits in ringBufSize (16 KB in NoPsram, 4 MB in WithPsram), spans multiple bufSize chunks
  size_t pcmSize = config.bufSize + 2048;
  size_t totalFileSize = kWavHeaderSize + pcmSize;

  std::vector<uint8_t> fileData(totalFileSize);
  for (size_t i = 0; i < kWavHeaderSize; i++) {
    fileData[i] = static_cast<uint8_t>(0xA0 + i);
  }
  std::vector<uint8_t> expectedPcm(pcmSize);
  for (size_t i = 0; i < pcmSize; i++) {
    expectedPcm[i] = static_cast<uint8_t>((i * 17 + 3) & 0xFF);
    fileData[kWavHeaderSize + i] = expectedPcm[i];
  }

  ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".wav"));
  ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(176 * 1024));

  bool headerConsumed = false;
  EXPECT_CALL(mockDecoder, begin()).Times(1);
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&headerConsumed, &fileData, kWavHeaderSize, kWavSampleRate, kWavChannels, kBlockAlign](
                          const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        DecodeResult res{};
        if (!headerConsumed) {
          EXPECT_GE(inSize, kWavHeaderSize);
          EXPECT_EQ(std::memcmp(in, fileData.data(), kWavHeaderSize), 0);
          headerConsumed = true;
          res.consumed += kWavHeaderSize;
        }

        const uint8_t* pcmIn = in + res.consumed;
        size_t pcmInSize = inSize - res.consumed;
        size_t maxToProcess = std::min(pcmInSize, pcmMaxSize);
        size_t bytesToProcess = (maxToProcess / kBlockAlign) * kBlockAlign;
        std::memcpy(pcmOut, pcmIn, bytesToProcess);
        res.consumed += bytesToProcess;
        res.pcmBytes = bytesToProcess;
        res.format.sampleRate = kWavSampleRate;
        res.format.channels = kWavChannels;
        res.format.byteRate = kWavSampleRate * kBlockAlign;
        return res;
      });

  // Track sampleProcessor calls to verify bytesLeftToPlay (-1), cumulative bytesPlayed, volume, and channels
  int expectedBytesPlayed = 0;
  EXPECT_CALL(
      mockSampleProcessor,
      processSamples(::testing::_, ::testing::_, -1, ::testing::_, kDefaultSinkVolume, kWavChannels))
      .WillRepeatedly([&expectedBytesPlayed](
                          uint8_t* inBuf,
                          size_t br,
                          int bytesLeftToPlay,
                          int bytesPlayed,
                          uint8_t volume,
                          uint8_t channels) {
        (void)inBuf;
        (void)bytesLeftToPlay;
        (void)volume;
        (void)channels;
        EXPECT_GT(br, 0U);
        EXPECT_EQ(bytesPlayed, expectedBytesPlayed);
        expectedBytesPlayed += static_cast<int>(br);
      });

  EXPECT_CALL(mockOutput, enable()).Times(1);
  EXPECT_CALL(mockOutput, updateConfig(kWavSampleRate, kWavChannels)).Times(1);
  EXPECT_CALL(mockSampleProcessor, setMaxFade(16384)).Times(2);
  EXPECT_CALL(mockOutput, disable()).Times(1);

  size_t writeCallIndex = 0;
  size_t startupZeroCalls = 0;
  size_t shutdownZeroCalls = 0;
  std::vector<uint8_t> actualPcm;
  actualPcm.reserve(pcmSize);

  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_))
      .WillRepeatedly([this, &writeCallIndex, &startupZeroCalls, &shutdownZeroCalls, &actualPcm](
                          const uint8_t* data, size_t size) {
        if (writeCallIndex < 4) {
          // 4 startup zero buffers before playAudio
          EXPECT_EQ(size, config.bufSize);
          startupZeroCalls++;
        } else if (actualPcm.size() < actualPcm.capacity()) {
          // Decoded PCM chunks during playAudio
          actualPcm.insert(actualPcm.end(), data, data + size);
        } else {
          // 8 shutdown zero buffers after playAudio
          EXPECT_EQ(size, config.bufSize);
          shutdownZeroCalls++;
        }
        writeCallIndex++;
        return true;
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  // Stage and activate playback (playStartTime = 0 -> no epoch wait)
  module.playFile("/test.wav", 0, 0);
  module.loop();

  // Simulate download already finished with the entire file in the ring buffer
  module.ringBuffer().write(fileData.data(), fileData.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  EXPECT_TRUE(headerConsumed);
  EXPECT_EQ(startupZeroCalls, 4U);
  EXPECT_EQ(shutdownZeroCalls, 8U);
  EXPECT_EQ(expectedBytesPlayed, static_cast<int>(pcmSize));
  EXPECT_EQ(actualPcm, expectedPcm);
  EXPECT_EQ(module.getBufferUsed(), 0);
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, ContinuousMp3StreamWith10xDecodeExpansion_StopsAfterFadeOutOnRequestStop) {
  constexpr uint32_t kMp3SampleRate = 44100;
  constexpr uint8_t kMp3Channels = 2;
  constexpr size_t kExpansionFactor = 10;
  constexpr size_t kMp3FrameInputBytes = 400; // 400 B compressed -> 4000 B PCM (<= PCM_OUT_BUF_SIZE = 4608)
  constexpr size_t kPcmBytesPerDecode = kMp3FrameInputBytes * kExpansionFactor;
  constexpr size_t kExpectedMaxFade = 16384;
  constexpr uint8_t kDefaultSinkVolume = 5;
  constexpr size_t kStopAtIteration = 5; // After 6 decode calls (24000 B played > 16384 B maxFade)

  ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".mp3"));
  ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(16000));

  EXPECT_CALL(mockDecoder, begin()).Times(1);
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([kMp3FrameInputBytes, kExpansionFactor, kMp3SampleRate, kMp3Channels](
                          const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        DecodeResult res{};
        size_t maxInput = std::min(inSize, std::min(kMp3FrameInputBytes, pcmMaxSize / kExpansionFactor));
        size_t pcmBytes = maxInput * kExpansionFactor;
        for (size_t i = 0; i < pcmBytes; i++) {
          pcmOut[i] = in[i / kExpansionFactor];
        }
        res.consumed = maxInput;
        res.pcmBytes = pcmBytes;
        res.format.sampleRate = kMp3SampleRate;
        res.format.channels = kMp3Channels;
        res.format.byteRate = 16000;
        return res;
      });

  std::vector<int> recordedBytesLeftToPlay;
  std::vector<int> recordedBytesPlayed;
  EXPECT_CALL(
      mockSampleProcessor,
      processSamples(::testing::_, kPcmBytesPerDecode, ::testing::_, ::testing::_, kDefaultSinkVolume, kMp3Channels))
      .WillRepeatedly([&recordedBytesLeftToPlay, &recordedBytesPlayed](
                          uint8_t* inBuf,
                          size_t br,
                          int bytesLeftToPlay,
                          int bytesPlayed,
                          uint8_t volume,
                          uint8_t channels) {
        (void)inBuf;
        (void)br;
        (void)volume;
        (void)channels;
        recordedBytesLeftToPlay.push_back(bytesLeftToPlay);
        recordedBytesPlayed.push_back(bytesPlayed);
      });

  EXPECT_CALL(mockOutput, enable()).Times(1);
  EXPECT_CALL(mockOutput, updateConfig(kMp3SampleRate, kMp3Channels)).Times(1);
  EXPECT_CALL(mockSampleProcessor, setMaxFade(kExpectedMaxFade)).Times(2);
  EXPECT_CALL(mockOutput, disable()).Times(1);

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();

  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Fill the entire ring buffer initially and keep _bufferWriteState = PROCESSING
  std::vector<uint8_t> fillChunk(config.ringBufSize, 0x5A);
  module.ringBuffer().write(fillChunk.data(), fillChunk.size(), 100);

  module.setOnPlayAudioLoop([&module, &fillChunk, kStopAtIteration](size_t iteration) {
    // Continuously top up the ring buffer to simulate an active download
    size_t freeSpace = module.ringBuffer().getFreeSize();
    if (freeSpace > 0) {
      module.ringBuffer().write(fillChunk.data(), freeSpace, 100);
    }

    if (iteration == kStopAtIteration) {
      module.stop();
    }
  });

  module.runAudioIteration();

  // 6 normal iterations (0..5) with bytesLeftToPlay == -1,
  // followed by 5 fade-out iterations (16384 -> 12384 -> 8384 -> 4384 -> 384 -> 0)
  std::vector<int> expectedBytesLeft = {-1, -1, -1, -1, -1, -1, 16384, 12384, 8384, 4384, 384};
  EXPECT_EQ(recordedBytesLeftToPlay, expectedBytesLeft);

  for (size_t i = 0; i < recordedBytesPlayed.size(); i++) {
    EXPECT_EQ(recordedBytesPlayed[i], static_cast<int>(i * kPcmBytesPerDecode));
  }

  // Ring buffer was continuously refilled, so it should still be full when playback stops
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(config.ringBufSize));
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

namespace {
// 1:1 "decoder": copies as many whole stereo 16-bit frames as fit, reports 44.1 kHz stereo
DecodeResult decodePassthroughStereo(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
  constexpr size_t kBlockAlign = 4;
  size_t bytes = (std::min(inSize, pcmMaxSize) / kBlockAlign) * kBlockAlign;
  std::memcpy(pcmOut, in, bytes);
  DecodeResult res{};
  res.consumed = bytes;
  res.pcmBytes = bytes;
  res.format.sampleRate = 44100;
  res.format.channels = 2;
  res.format.byteRate = 44100 * kBlockAlign;
  return res;
}
} // namespace

TEST_P(StandardAudioModulePlayTest, PrebufferWait_WaitsUntilPrebufferSizeReachedBeforeDecoding) {
  constexpr size_t kChunkSize = 1000; // data arriving per prebuffer wait iteration
  constexpr uint32_t kByteRate = 16000;

  ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(kByteRate));

  // calculatePrebufferSize(): host prebuffer ms * byte rate, at least bufSize, at most ringBufSize
  size_t prebufferSize = static_cast<size_t>(config.defaultHostPrebufferMs) * kByteRate / 1000;
  prebufferSize = std::max(prebufferSize, config.bufSize);
  prebufferSize = std::min(prebufferSize, config.ringBufSize);
  size_t expectedWaitIterations = (prebufferSize + kChunkSize - 1) / kChunkSize;

  size_t totalWritten = 0;
  size_t writtenAtFirstDecode = 0;
  bool decodeCalled = false;
  EXPECT_CALL(mockDecoder, begin()).Times(1);
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        if (!decodeCalled) {
          decodeCalled = true;
          writtenAtFirstDecode = totalWritten;
        }
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Download is "running" (write state PROCESSING), ring buffer is empty at the start
  std::vector<uint8_t> chunk(kChunkSize, 0x11);
  size_t waitIterations = 0;
  module.setOnPrebufferWaitLoop([&](size_t iteration) {
    EXPECT_EQ(iteration, waitIterations);
    EXPECT_STREQ(module.getPlayState(), "PREBUFFER");
    EXPECT_FALSE(decodeCalled);
    module.ringBuffer().write(chunk.data(), chunk.size(), 100);
    totalWritten += chunk.size();
    waitIterations++;
  });

  // Once playback starts, the "download" finishes so playAudio can drain the buffer and end
  module.setOnPlayAudioLoop([&](size_t) { module.setBufferWriteState(BufferState::STOPPED); });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, expectedWaitIterations);
  EXPECT_GE(writtenAtFirstDecode, prebufferSize);
  EXPECT_LT(writtenAtFirstDecode - kChunkSize, prebufferSize); // stopped waiting as soon as the target was reached
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
  EXPECT_EQ(module.getBufferUsed(), 0);
}

TEST_P(StandardAudioModulePlayTest, PrebufferWait_SkippedWhenDownloadAlreadyFinished) {
  constexpr size_t kDataSize = 1000; // far below the prebuffer size

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(kDataSize, 0x22);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED); // download ended before reaching the prebuffer size

  size_t waitIterations = 0;
  module.setOnPrebufferWaitLoop([&](size_t) { waitIterations++; });

  size_t playedBytes = 0;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&playedBytes](uint8_t*, size_t br, int, int, uint8_t, uint8_t) { playedBytes += br; });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, 0U);
  EXPECT_EQ(playedBytes, kDataSize);
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
}

TEST_P(StandardAudioModulePlayTest, PrebufferWait_AbortedByRequestStop) {
  constexpr size_t kStopAtIteration = 2;

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .Times(0);

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Download keeps running but never delivers any data
  size_t waitIterations = 0;
  module.setOnPrebufferWaitLoop([&](size_t iteration) {
    waitIterations++;
    if (iteration == kStopAtIteration) {
      module.stop();
    }
  });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, kStopAtIteration + 1);
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferUsed(), 0);
}

TEST_P(StandardAudioModulePlayTest, PlayStartTimeWait_WaitsUntilStartTimeBeforeDecoding) {
  constexpr unsigned long kNow = 1000;
  constexpr unsigned long kWaitMs = 500;
  constexpr unsigned long kAdvancePerIteration = 100; // fake time advance in each wait loop iteration
  constexpr size_t kDataSize = 1000;

  fakeTime.setTime(kNow);

  bool decodeCalled = false;
  unsigned long timeAtFirstDecode = 0;
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        if (!decodeCalled) {
          decodeCalled = true;
          timeAtFirstDecode = fakeTime.millis();
        }
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, kNow + kWaitMs);
  module.loop();

  std::vector<uint8_t> data(kDataSize, 0x33);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED); // skip prebuffer wait

  size_t waitIterations = 0;
  module.setOnPlayStartTimeWaitLoop([&](size_t iteration) {
    EXPECT_EQ(iteration, waitIterations);
    EXPECT_STREQ(module.getPlayState(), "WAITING");
    EXPECT_FALSE(decodeCalled);
    fakeTime.advanceTime(kAdvancePerIteration);
    waitIterations++;
  });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, kWaitMs / kAdvancePerIteration);
  EXPECT_EQ(timeAtFirstDecode, kNow + kWaitMs);
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, PlayStartTimeWait_UsesSyncClockOffsetInsteadOfSystemTime) {
  class FixedSyncClock : public SyncClock {
  public:
    int64_t offsetUs = 0;
    bool getEpochOffsetUs(int64_t& outOffsetUs) const override {
      outOffsetUs = offsetUs;
      return true;
    }
  };

  constexpr unsigned long kNow = 1000;
  constexpr unsigned long kWaitMs = 500;
  constexpr unsigned long kAdvancePerIteration = 100;
  constexpr size_t kDataSize = 1000;

  fakeTime.setTime(kNow);
  // System time (built-in SNTP) is 300 ms ahead; the synchronized epoch equals the monotonic time
  fakeTime.setCurrentUs(fakeTime.monotonicUs() + 300000);
  FixedSyncClock syncClock;

  bool decodeCalled = false;
  unsigned long timeAtFirstDecode = 0;
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        if (!decodeCalled) {
          decodeCalled = true;
          timeAtFirstDecode = fakeTime.millis();
        }
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.setSyncClock(&syncClock);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, kNow + kWaitMs);
  module.loop();

  std::vector<uint8_t> data(kDataSize, 0x33);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  size_t waitIterations = 0;
  module.setOnPlayStartTimeWaitLoop([&](size_t) {
    fakeTime.advanceTime(kAdvancePerIteration);
    waitIterations++;
  });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, kWaitMs / kAdvancePerIteration);
  EXPECT_EQ(timeAtFirstDecode, kNow + kWaitMs);
}

TEST_P(StandardAudioModulePlayTest, PlayStartTimeWait_SkippedWhenStartTimeAlreadyPassed) {
  constexpr unsigned long kNow = 1000;
  constexpr size_t kDataSize = 1000;

  fakeTime.setTime(kNow);

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, kNow - 1); // start time in the past
  module.loop();

  std::vector<uint8_t> data(kDataSize, 0x33);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  size_t waitIterations = 0;
  module.setOnPlayStartTimeWaitLoop([&](size_t) { waitIterations++; });

  size_t playedBytes = 0;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&playedBytes](uint8_t*, size_t br, int, int, uint8_t, uint8_t) { playedBytes += br; });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, 0U);
  EXPECT_EQ(playedBytes, kDataSize);
  EXPECT_EQ(fakeTime.millis(), kNow);
}

TEST_P(StandardAudioModulePlayTest, PlayStartTimeWait_SkippedWhenStartTimeTooFarInFuture) {
  constexpr unsigned long kNow = 1000;
  constexpr size_t kDataSize = 1000;
  // StandardAudioModule::MAX_PLAY_WAIT_TIME_MS is 15000: exactly the limit and above -> no wait
  const unsigned long waitTimesMs[] = {15000, 20000, 60000};

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  size_t playedBytes = 0;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&playedBytes](uint8_t*, size_t br, int, int, uint8_t, uint8_t) { playedBytes += br; });

  for (unsigned long waitMs : waitTimesMs) {
    SCOPED_TRACE(::testing::Message() << "waitMs=" << waitMs);
    fakeTime.setTime(kNow);
    playedBytes = 0;

    TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
    module.addDecoder(mockDecoder);
    module.setup();
    module.playHost("http://stream.example.com/live.mp3", 0, kNow + waitMs);
    module.loop();

    std::vector<uint8_t> data(kDataSize, 0x33);
    module.ringBuffer().write(data.data(), data.size(), 100);
    module.setBufferWriteState(BufferState::STOPPED);

    size_t waitIterations = 0;
    module.setOnPlayStartTimeWaitLoop([&](size_t) { waitIterations++; });

    module.runAudioIteration();

    EXPECT_EQ(waitIterations, 0U);
    EXPECT_EQ(playedBytes, kDataSize);
  }
}

TEST_P(StandardAudioModulePlayTest, PlayStartTimeWait_AbortedByRequestStop) {
  constexpr unsigned long kNow = 1000;
  constexpr unsigned long kWaitMs = 5000;
  constexpr unsigned long kAdvancePerIteration = 100;
  constexpr size_t kStopAtIteration = 2;
  constexpr size_t kDataSize = 1000;

  fakeTime.setTime(kNow);

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, kNow + kWaitMs);
  module.loop();

  std::vector<uint8_t> data(kDataSize, 0x33);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  size_t waitIterations = 0;
  module.setOnPlayStartTimeWaitLoop([&](size_t iteration) {
    fakeTime.advanceTime(kAdvancePerIteration);
    waitIterations++;
    if (iteration == kStopAtIteration) {
      module.stop();
    }
  });

  module.runAudioIteration();

  EXPECT_EQ(waitIterations, kStopAtIteration + 1);
  EXPECT_EQ(fakeTime.millis(), kNow + (kStopAtIteration + 1) * kAdvancePerIteration); // did not wait for the full 5 s
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
}

TEST_P(StandardAudioModulePlayTest, Underrun_TemporaryRingBufferEmpty_PlaysZerosAndRestartsFadeIn) {
  constexpr size_t kUnderrunIterations = 3;

  // No prebuffer wait: the test feeds less data than bufSize (the minimum non-zero prebuffer size)
  ON_CALL(mockPreferences, getUInt(::testing::StrEq("hostPrebufferMs"), ::testing::_)).WillByDefault(::testing::Return(0));

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  std::vector<int> recordedBytesPlayed;
  std::vector<int> recordedBytesLeftToPlay;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&](uint8_t*, size_t, int bytesLeftToPlay, int bytesPlayed, uint8_t, uint8_t) {
        recordedBytesLeftToPlay.push_back(bytesLeftToPlay);
        recordedBytesPlayed.push_back(bytesPlayed);
      });

  // Record every output write: 'D' = audio data (non-zero bytes), 'Z' = silence (all zero bytes)
  std::string writeKinds;
  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_)).WillRepeatedly([&writeKinds](const uint8_t* data, size_t size) {
    bool allZero = std::all_of(data, data + size, [](uint8_t b) { return b == 0; });
    writeKinds += allZero ? 'Z' : 'D';
    return true;
  });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Initial data reaches the prebuffer size; the download is still running (PROCESSING)
  std::vector<uint8_t> chunk(4096, 0x55);
  module.ringBuffer().write(chunk.data(), chunk.size(), 100);

  // iteration 0: chunk played; iterations 1..3: ring buffer empty (underrun); then new data arrives; then download ends
  module.setOnPlayAudioLoop([&](size_t iteration) {
    if (iteration == kUnderrunIterations) {
      module.ringBuffer().write(chunk.data(), chunk.size(), 100);
    } else if (iteration == kUnderrunIterations + 1) {
      module.setBufferWriteState(BufferState::STOPPED);
    }
  });

  module.runAudioIteration();

  // 4 startup zeros, data, 3 underrun zeros, data, 8 shutdown zeros
  EXPECT_EQ(writeKinds, "ZZZZ"
                        "D"
                        "ZZZ"
                        "D"
                        "ZZZZZZZZ");
  // fade-in restarts after the underrun: bytesPlayed is reset to 0 for the data following the silence
  EXPECT_EQ(recordedBytesPlayed, (std::vector<int>{0, 0}));
  EXPECT_EQ(recordedBytesLeftToPlay, (std::vector<int>{-1, -1}));
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED); // underrun alone is not an error
}

TEST_P(StandardAudioModulePlayTest, Underrun_NoDataForMaxPlayZeroRead_StopsWithReadError) {
  constexpr size_t kMaxPlayZeroRead = 2048; // StandardAudioModule::MAX_PLAY_ZERO_READ

  // No prebuffer wait: the test feeds less data than bufSize (the minimum non-zero prebuffer size)
  ON_CALL(mockPreferences, getUInt(::testing::StrEq("hostPrebufferMs"), ::testing::_)).WillByDefault(::testing::Return(0));

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  std::string writeKinds;
  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_)).WillRepeatedly([&writeKinds](const uint8_t* data, size_t size) {
    bool allZero = std::all_of(data, data + size, [](uint8_t b) { return b == 0; });
    writeKinds += allZero ? 'Z' : 'D';
    return true;
  });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Prebuffer is reached, then the download stalls: PROCESSING forever, but no more data arrives
  std::vector<uint8_t> chunk(4096, 0x55);
  module.ringBuffer().write(chunk.data(), chunk.size(), 100);

  size_t underrunIterations = 0;
  module.setOnPlayAudioLoop([&](size_t iteration) {
    if (iteration > 0) {
      underrunIterations++;
    }
  });

  module.runAudioIteration();

  // The kMaxPlayZeroRead-th consecutive underrun is not played, it aborts instead
  EXPECT_EQ(underrunIterations, kMaxPlayZeroRead - 1);
  EXPECT_EQ(static_cast<size_t>(std::count(writeKinds.begin(), writeKinds.end(), 'D')), 1U);
  EXPECT_EQ(static_cast<size_t>(std::count(writeKinds.begin(), writeKinds.end(), 'Z')), 4 + (kMaxPlayZeroRead - 1) + 8);
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::ERROR);
  EXPECT_EQ(module.getBufferReadErrorCount(), 1U);
}

TEST_P(StandardAudioModulePlayTest, OutputWriteFails_StopsPlaybackAndStillShutsDownOutput) {
  constexpr size_t kStartupZeroWrites = 4;

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  size_t processSamplesCalls = 0;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&processSamplesCalls](uint8_t*, size_t, int, int, uint8_t, uint8_t) { processSamplesCalls++; });

  // The first write after the startup zeros (the first audio data) fails
  size_t writeCalls = 0;
  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_)).WillRepeatedly([&writeCalls](const uint8_t*, size_t) {
    return writeCalls++ != kStartupZeroWrites;
  });
  EXPECT_CALL(mockOutput, disable()).Times(1);

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(config.bufSize * 3, 0x44); // much more than one decode call can handle
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  EXPECT_EQ(processSamplesCalls, 1U);  // playback stopped after the failed write
  EXPECT_EQ(writeCalls, 4U + 1U + 8U); // startup zeros, the failed write, shutdown zeros (still sent)
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
}

TEST_P(StandardAudioModulePlayTest, DecoderSkipsNonAudioData_DoesNotPlayZerosOrFail) {
  constexpr size_t kMetadataSize = 100; // e.g. an ID3 tag
  constexpr size_t kAudioSize = 900;

  size_t decodeCalls = 0;
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&decodeCalls, kMetadataSize](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        if (decodeCalls++ == 0) {
          DecodeResult res{};
          res.consumed = std::min(inSize, kMetadataSize); // consumed, but no PCM produced
          return res;
        }
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  size_t playedBytes = 0;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&playedBytes](uint8_t*, size_t br, int, int, uint8_t, uint8_t) { playedBytes += br; });

  std::string writeKinds;
  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_)).WillRepeatedly([&writeKinds](const uint8_t* data, size_t size) {
    bool allZero = std::all_of(data, data + size, [](uint8_t b) { return b == 0; });
    writeKinds += allZero ? 'Z' : 'D';
    return true;
  });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(kMetadataSize + kAudioSize, 0x66);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  EXPECT_EQ(playedBytes, kAudioSize);
  // no silence is inserted for the skipped metadata: startup zeros, one data write, shutdown zeros
  EXPECT_EQ(writeKinds, "ZZZZ"
                        "D"
                        "ZZZZZZZZ");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, DecoderError_StopsWithReadError) {
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillOnce([](const uint8_t*, size_t, uint8_t*, size_t) {
        DecodeResult res{};
        res.error = true;
        return res;
      });
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .Times(0);

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(1000, 0x77);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::ERROR);
  EXPECT_EQ(module.getBufferReadErrorCount(), 1U);
}

TEST_P(StandardAudioModulePlayTest, DecoderStuckOnFullInputBuffer_StopsWithReadError) {
  // Decoder consumes nothing and produces nothing although the whole input buffer is full -> would never progress
  EXPECT_CALL(mockDecoder, decode(::testing::_, config.bufSize, ::testing::_, ::testing::_))
      .WillOnce(::testing::Return(DecodeResult{}));
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .Times(0);

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(config.bufSize * 2, 0x88);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::ERROR);
  EXPECT_EQ(module.getBufferReadErrorCount(), 1U);
}

TEST_P(StandardAudioModulePlayTest, FormatChangeDuringPlayback_ReconfiguresOutputAndFadeLength) {
  // 44.1 kHz stereo -> maxFade 16384; 22.05 kHz mono -> maxFade 4096
  size_t decodeCalls = 0;
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&decodeCalls](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        DecodeResult res = decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
        if (decodeCalls++ > 0) {
          res.format.sampleRate = 22050;
          res.format.channels = 1;
        }
        return res;
      });

  std::vector<uint8_t> channelsPerCall;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&channelsPerCall](uint8_t*, size_t, int, int, uint8_t, uint8_t channels) {
        channelsPerCall.push_back(channels);
      });

  EXPECT_CALL(mockSampleProcessor, setMaxFade(16384)).Times(::testing::AtLeast(1));
  EXPECT_CALL(mockSampleProcessor, setMaxFade(4096)).Times(1);
  EXPECT_CALL(mockOutput, updateConfig(44100, 2)).Times(1);
  EXPECT_CALL(mockOutput, updateConfig(22050, 1)).Times(1);

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(9216, 0x99); // needs at least two decode calls
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  ASSERT_GE(channelsPerCall.size(), 2U);
  EXPECT_EQ(channelsPerCall.front(), 2);
  EXPECT_EQ(channelsPerCall.back(), 1);
}

TEST_P(StandardAudioModulePlayTest, ResumeFromPause_DoesNotRestartDecoderAndPlaysData) {
  constexpr size_t kDataSize = 1000;

  EXPECT_CALL(mockDecoder, begin()).Times(0);
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodePassthroughStereo(in, inSize, pcmOut, pcmMaxSize);
      });

  size_t playedBytes = 0;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&playedBytes](uint8_t*, size_t br, int, int, uint8_t, uint8_t) { playedBytes += br; });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  std::vector<uint8_t> data(kDataSize, 0xAA);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);
  module.setResumeFromPause(true);

  module.runAudioIteration();

  EXPECT_EQ(playedBytes, kDataSize);
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
}

namespace {
// Like decodePassthroughStereo, but consumes at most maxBytes per call (e.g. a codec frame that is smaller than the input)
DecodeResult decodeStereoChunked(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize, size_t maxBytes) {
  return decodePassthroughStereo(in, std::min(inSize, maxBytes), pcmOut, pcmMaxSize);
}
} // namespace

TEST_P(StandardAudioModulePlayTest, DecoderConsumesPartially_KeepsLeftoverAndPlaysAllBytesInOrder) {
  constexpr size_t kBytesPerDecode = 700; // never matches the input buffer fill level -> leftover is moved every time
  size_t dataSize = config.bufSize * 2 + 300;

  std::vector<uint8_t> data(dataSize);
  for (size_t i = 0; i < dataSize; i++) {
    data[i] = static_cast<uint8_t>(i * 7 + 1);
  }

  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([kBytesPerDecode](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodeStereoChunked(in, inSize, pcmOut, pcmMaxSize, kBytesPerDecode);
      });

  // Collect everything written to the output (including the zero buffers sent before and after playback)
  std::vector<std::vector<uint8_t>> writes;
  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_)).WillRepeatedly([&writes](const uint8_t* buf, size_t size) {
    writes.emplace_back(buf, buf + size);
    return true;
  });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.runAudioIteration();

  constexpr size_t kStartupZeroWrites = 4;
  constexpr size_t kShutdownZeroWrites = 8;
  ASSERT_GT(writes.size(), kStartupZeroWrites + kShutdownZeroWrites);
  std::vector<uint8_t> actualPcm;
  for (size_t i = kStartupZeroWrites; i < writes.size() - kShutdownZeroWrites; i++) {
    EXPECT_LE(writes[i].size(), kBytesPerDecode);
    actualPcm.insert(actualPcm.end(), writes[i].begin(), writes[i].end());
  }
  EXPECT_EQ(actualPcm, data);
  EXPECT_EQ(module.getBufferUsed(), 0);
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, RequestStopEarlyInPlayback_FadeOutIsAsLongAsPlayedBytes) {
  constexpr size_t kBytesPerDecode = 1000;
  constexpr size_t kStopAtIteration = 2; // stop after 3 decode calls = 3000 bytes played, less than maxFade (16384)

  ON_CALL(mockPreferences, getUInt(::testing::StrEq("hostPrebufferMs"), ::testing::_)).WillByDefault(::testing::Return(0));
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([kBytesPerDecode](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodeStereoChunked(in, inSize, pcmOut, pcmMaxSize, kBytesPerDecode);
      });

  std::vector<int> recordedBytesLeftToPlay;
  std::vector<int> recordedBytesPlayed;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&](uint8_t*, size_t, int bytesLeftToPlay, int bytesPlayed, uint8_t, uint8_t) {
        recordedBytesLeftToPlay.push_back(bytesLeftToPlay);
        recordedBytesPlayed.push_back(bytesPlayed);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Plenty of data, download keeps running (PROCESSING)
  std::vector<uint8_t> data(8000, 0x12);
  module.ringBuffer().write(data.data(), data.size(), 100);

  module.setOnPlayAudioLoop([&](size_t iteration) {
    if (iteration == kStopAtIteration) {
      module.stop();
    }
  });

  module.runAudioIteration();

  // 3 normal calls, then a fade-out of exactly the 3000 bytes that were played so far
  EXPECT_EQ(recordedBytesLeftToPlay, (std::vector<int>{-1, -1, -1, 3000, 2000, 1000}));
  EXPECT_EQ(recordedBytesPlayed, (std::vector<int>{0, 1000, 2000, 3000, 4000, 5000}));
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, RequestStopWhileDataRunsOut_EndsWithoutErrorBeforeFadeOutCompletes) {
  constexpr size_t kBytesPerDecode = 1000;

  ON_CALL(mockPreferences, getUInt(::testing::StrEq("hostPrebufferMs"), ::testing::_)).WillByDefault(::testing::Return(0));
  EXPECT_CALL(mockDecoder, decode(::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([kBytesPerDecode](const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) {
        return decodeStereoChunked(in, inSize, pcmOut, pcmMaxSize, kBytesPerDecode);
      });

  std::vector<int> recordedBytesLeftToPlay;
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .WillRepeatedly([&recordedBytesLeftToPlay](uint8_t*, size_t, int bytesLeftToPlay, int, uint8_t, uint8_t) {
        recordedBytesLeftToPlay.push_back(bytesLeftToPlay);
      });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setup();
  module.playHost("http://stream.example.com/live.mp3", 0, 0);
  module.loop();

  // Only 2 decode calls worth of data; the download has finished
  std::vector<uint8_t> data(2 * kBytesPerDecode, 0x12);
  module.ringBuffer().write(data.data(), data.size(), 100);
  module.setBufferWriteState(BufferState::STOPPED);

  module.setOnPlayAudioLoop([&](size_t iteration) {
    if (iteration == 0) {
      module.stop(); // 1000 bytes played, 1000 bytes left: fade-out would need 1000 bytes
    }
  });

  module.runAudioIteration();

  // The remaining 1000 bytes are played as the fade-out; afterwards no data is left, which ends playback normally
  EXPECT_EQ(recordedBytesLeftToPlay, (std::vector<int>{-1, 1000}));
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModulePlayTest, NoDecoderAvailable_OnlySendsSilenceAndStops) {
  EXPECT_CALL(mockOutput, enable()).Times(1);
  EXPECT_CALL(mockOutput, disable()).Times(1);
  EXPECT_CALL(mockSampleProcessor, processSamples(::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_, ::testing::_))
      .Times(0);

  std::string writeKinds;
  EXPECT_CALL(mockOutput, write(::testing::_, ::testing::_)).WillRepeatedly([&writeKinds](const uint8_t* data, size_t size) {
    bool allZero = std::all_of(data, data + size, [](uint8_t b) { return b == 0; });
    writeKinds += allZero ? 'Z' : 'D';
    return true;
  });

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.setup(); // no decoder added

  module.runAudioIteration();

  EXPECT_EQ(writeKinds, "ZZZZ"
                        "ZZZZZZZZ");
  EXPECT_STREQ(module.getPlayState(), "STOPPED");
  EXPECT_EQ(module.getBufferReadState(), BufferState::STOPPED);
}

INSTANTIATE_TEST_SUITE_P(
    AudioConfigs,
    StandardAudioModulePlayTest,
    ::testing::Values(kNoPsramParam, kWithPsramParam),
    audioConfigParamName);
