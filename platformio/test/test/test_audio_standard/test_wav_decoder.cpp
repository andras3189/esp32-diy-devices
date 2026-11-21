#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

#include "decoder/WavDecoder.h"

namespace {
// Builds a standard 44-byte little-endian PCM WAV header ("RIFF" + "WAVE" + "fmt " + "data")
std::vector<uint8_t> makeWavHeader(uint32_t sampleRate, uint16_t channels, uint16_t bitsPerSample, uint32_t dataSize) {
  std::vector<uint8_t> h(44, 0);
  uint16_t blockAlign = channels * (bitsPerSample / 8);
  uint32_t byteRate = sampleRate * blockAlign;
  uint32_t riffChunkSize = 36 + dataSize;
  uint32_t fmtChunkSize = 16;
  uint16_t audioFormatPcm = 1;

  std::memcpy(&h[0], "RIFF", 4);
  std::memcpy(&h[4], &riffChunkSize, 4);
  std::memcpy(&h[8], "WAVE", 4);
  std::memcpy(&h[12], "fmt ", 4);
  std::memcpy(&h[16], &fmtChunkSize, 4);
  std::memcpy(&h[20], &audioFormatPcm, 2);
  std::memcpy(&h[22], &channels, 2);
  std::memcpy(&h[24], &sampleRate, 4);
  std::memcpy(&h[28], &byteRate, 4);
  std::memcpy(&h[32], &blockAlign, 2);
  std::memcpy(&h[34], &bitsPerSample, 2);
  std::memcpy(&h[36], "data", 4);
  std::memcpy(&h[40], &dataSize, 4);
  return h;
}
} // namespace

TEST(WavDecoderTest, ValidHeaderAndPcmInSingleCall_ParsesFormatAndCopiesPcmBytes) {
  constexpr uint32_t kSampleRate = 44100;
  constexpr uint16_t kChannels = 2;
  constexpr uint16_t kBitsPerSample = 16;
  constexpr uint32_t kPcmSize = 64; // 16 stereo frames

  std::vector<uint8_t> fileBytes = makeWavHeader(kSampleRate, kChannels, kBitsPerSample, kPcmSize);
  std::vector<uint8_t> expectedPcm(kPcmSize);
  for (size_t i = 0; i < kPcmSize; i++) {
    expectedPcm[i] = static_cast<uint8_t>((i * 19 + 7) & 0xFF);
  }
  fileBytes.insert(fileBytes.end(), expectedPcm.begin(), expectedPcm.end());

  WavDecoder decoder;
  decoder.begin(fileBytes.size());

  std::vector<uint8_t> pcmOut(256, 0);
  DecodeResult res = decoder.decode(fileBytes.data(), fileBytes.size(), pcmOut.data(), pcmOut.size());

  EXPECT_FALSE(res.error);
  EXPECT_EQ(res.consumed, 44U + kPcmSize);
  EXPECT_EQ(res.pcmBytes, kPcmSize);
  EXPECT_EQ(res.format.sampleRate, kSampleRate);
  EXPECT_EQ(res.format.channels, kChannels);
  EXPECT_EQ(res.format.byteRate, kSampleRate * 4);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + res.pcmBytes), expectedPcm);
}

TEST(WavDecoderTest, SplitHeaderAcrossMultipleCalls_ProducesPcmOnlyAfterFullHeaderArrives) {
  constexpr uint32_t kSampleRate = 22050;
  constexpr uint16_t kChannels = 1; // Mono 16-bit -> blockAlign = 2
  constexpr uint16_t kBitsPerSample = 16;
  constexpr uint32_t kPcmSize = 20;

  std::vector<uint8_t> fileBytes = makeWavHeader(kSampleRate, kChannels, kBitsPerSample, kPcmSize);
  std::vector<uint8_t> expectedPcm(kPcmSize);
  for (size_t i = 0; i < kPcmSize; i++) {
    expectedPcm[i] = static_cast<uint8_t>(0x30 + i);
  }
  fileBytes.insert(fileBytes.end(), expectedPcm.begin(), expectedPcm.end());

  WavDecoder decoder;
  decoder.begin(fileBytes.size());
  std::vector<uint8_t> pcmOut(128, 0);

  // 1st call: first 10 bytes of header
  DecodeResult res1 = decoder.decode(fileBytes.data(), 10, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res1.error);
  EXPECT_EQ(res1.consumed, 10U);
  EXPECT_EQ(res1.pcmBytes, 0U);

  // 2nd call: next 20 bytes of header (30/44 total)
  DecodeResult res2 = decoder.decode(fileBytes.data() + 10, 20, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res2.error);
  EXPECT_EQ(res2.consumed, 20U);
  EXPECT_EQ(res2.pcmBytes, 0U);

  // 3rd call: remaining 14 bytes of header + all 20 bytes of PCM
  DecodeResult res3 = decoder.decode(fileBytes.data() + 30, 14 + kPcmSize, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res3.error);
  EXPECT_EQ(res3.consumed, 14U + kPcmSize);
  EXPECT_EQ(res3.pcmBytes, kPcmSize);
  EXPECT_EQ(res3.format.sampleRate, kSampleRate);
  EXPECT_EQ(res3.format.channels, kChannels);
  EXPECT_EQ(res3.format.byteRate, kSampleRate * 2);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + res3.pcmBytes), expectedPcm);
}

TEST(WavDecoderTest, UnalignedInputAndOutputSizes_ProcessesOnlyWholeFramesAndLeavesRemainder) {
  // Stereo 16-bit -> 1 frame = 4 bytes (blockAlign = 4)
  constexpr uint32_t kSampleRate = 48000;
  constexpr uint16_t kChannels = 2;
  constexpr uint16_t kBitsPerSample = 16;
  constexpr uint32_t kPcmSize = 16;

  std::vector<uint8_t> header = makeWavHeader(kSampleRate, kChannels, kBitsPerSample, kPcmSize);
  std::vector<uint8_t> pcmData(kPcmSize);
  for (size_t i = 0; i < kPcmSize; i++) {
    pcmData[i] = static_cast<uint8_t>(0x80 + i);
  }

  WavDecoder decoder;
  decoder.begin(44 + kPcmSize);
  std::vector<uint8_t> pcmOut(64, 0);

  // Consume the 44-byte header first
  DecodeResult headerRes = decoder.decode(header.data(), header.size(), pcmOut.data(), pcmOut.size());
  ASSERT_FALSE(headerRes.error);
  ASSERT_EQ(headerRes.consumed, 44U);
  ASSERT_EQ(headerRes.pcmBytes, 0U);

  // Feed 11 bytes of PCM (2 whole 4-byte frames = 8 bytes + 3 leftover bytes)
  DecodeResult res1 = decoder.decode(pcmData.data(), 11, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res1.error);
  EXPECT_EQ(res1.consumed, 8U);
  EXPECT_EQ(res1.pcmBytes, 8U);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + 8), std::vector<uint8_t>(pcmData.begin(), pcmData.begin() + 8));

  // Feed the remaining 8 bytes of PCM, but limit pcmMaxSize to 7 bytes (only 1 whole 4-byte frame fits)
  DecodeResult res2 = decoder.decode(pcmData.data() + 8, 8, pcmOut.data(), 7);
  EXPECT_FALSE(res2.error);
  EXPECT_EQ(res2.consumed, 4U);
  EXPECT_EQ(res2.pcmBytes, 4U);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + 4), std::vector<uint8_t>(pcmData.begin() + 8, pcmData.begin() + 12));
}

TEST(WavDecoderTest, InvalidRiffOrWaveSignature_ReportsError) {
  std::vector<uint8_t> pcmOut(64, 0);

  // Case 1: Missing "RIFF"
  {
    std::vector<uint8_t> badRiff = makeWavHeader(44100, 2, 16, 100);
    std::memcpy(&badRiff[0], "NOPE", 4);

    WavDecoder decoder;
    decoder.begin(badRiff.size());
    DecodeResult res = decoder.decode(badRiff.data(), badRiff.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_EQ(res.pcmBytes, 0U);
  }

  // Case 2: Missing "WAVE"
  {
    std::vector<uint8_t> badWave = makeWavHeader(44100, 2, 16, 100);
    std::memcpy(&badWave[8], "AVI ", 4);

    WavDecoder decoder;
    decoder.begin(badWave.size());
    DecodeResult res = decoder.decode(badWave.data(), badWave.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_EQ(res.pcmBytes, 0U);
  }
}

TEST(WavDecoderTest, BeginAfterErrorOrPreviousStream_ResetsStateAndDecodesNewStream) {
  WavDecoder decoder;
  std::vector<uint8_t> pcmOut(64, 0);

  // 1st stream fails with invalid header
  std::vector<uint8_t> invalidHeader(44, 0xFF);
  decoder.begin(invalidHeader.size());
  DecodeResult badRes = decoder.decode(invalidHeader.data(), invalidHeader.size(), pcmOut.data(), pcmOut.size());
  ASSERT_TRUE(badRes.error);

  // 2nd stream: begin() resets the decoder and decodes a valid 16 kHz mono WAV
  std::vector<uint8_t> validStream = makeWavHeader(16000, 1, 16, 8);
  std::vector<uint8_t> expectedPcm = {1, 2, 3, 4, 5, 6, 7, 8};
  validStream.insert(validStream.end(), expectedPcm.begin(), expectedPcm.end());

  decoder.begin(validStream.size());
  DecodeResult goodRes = decoder.decode(validStream.data(), validStream.size(), pcmOut.data(), pcmOut.size());

  EXPECT_FALSE(goodRes.error);
  EXPECT_EQ(goodRes.consumed, 44U + 8U);
  EXPECT_EQ(goodRes.pcmBytes, 8U);
  EXPECT_EQ(goodRes.format.sampleRate, 16000U);
  EXPECT_EQ(goodRes.format.channels, 1U);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + 8), expectedPcm);
}
