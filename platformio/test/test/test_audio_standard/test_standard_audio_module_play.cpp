#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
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
  EXPECT_CALL(mockDecoder, begin(::testing::_)).Times(1);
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

INSTANTIATE_TEST_SUITE_P(
    AudioConfigs,
    StandardAudioModulePlayTest,
    ::testing::Values(kNoPsramParam, kWithPsramParam),
    audioConfigParamName);
