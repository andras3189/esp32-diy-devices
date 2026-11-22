#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

#include "decoder/WavDecoder.h"

namespace {
// Appends a 12-byte "RIFF" + size + "WAVE" container header to a buffer
void appendRiffWaveHeader(std::vector<uint8_t>& buf, uint32_t riffChunkSize = 1000) {
  size_t pos = buf.size();
  buf.resize(pos + 12, 0);
  std::memcpy(&buf[pos], "RIFF", 4);
  std::memcpy(&buf[pos + 4], &riffChunkSize, 4);
  std::memcpy(&buf[pos + 8], "WAVE", 4);
}

// Appends an 8-byte chunk header (4-char ID + 32-bit size)
void appendChunkHeader(std::vector<uint8_t>& buf, const char id[4], uint32_t chunkSize) {
  size_t pos = buf.size();
  buf.resize(pos + 8, 0);
  std::memcpy(&buf[pos], id, 4);
  std::memcpy(&buf[pos + 4], &chunkSize, 4);
}

// Appends a "fmt " chunk (16-byte standard body + optional extra bytes + RIFF word-alignment pad byte if odd)
void appendFmtChunk(
    std::vector<uint8_t>& buf,
    uint32_t sampleRate,
    uint16_t channels,
    uint16_t bitsPerSample,
    uint32_t extraFmtBytes = 0) {
  uint32_t fmtChunkSize = 16 + extraFmtBytes;
  appendChunkHeader(buf, "fmt ", fmtChunkSize);

  uint16_t audioFormatPcm = 1;
  uint16_t blockAlign = channels * (bitsPerSample / 8);
  uint32_t byteRate = sampleRate * blockAlign;

  size_t pos = buf.size();
  buf.resize(pos + 16 + extraFmtBytes + (fmtChunkSize & 1), 0xEE);
  std::memcpy(&buf[pos], &audioFormatPcm, 2);
  std::memcpy(&buf[pos + 2], &channels, 2);
  std::memcpy(&buf[pos + 4], &sampleRate, 4);
  std::memcpy(&buf[pos + 8], &byteRate, 4);
  std::memcpy(&buf[pos + 12], &blockAlign, 2);
  std::memcpy(&buf[pos + 14], &bitsPerSample, 2);
}

// Builds a standard 44-byte little-endian PCM WAV header ("RIFF" + "WAVE" + "fmt " + "data")
std::vector<uint8_t> makeWavHeader(uint32_t sampleRate, uint16_t channels, uint16_t bitsPerSample, uint32_t dataSize) {
  std::vector<uint8_t> h;
  h.reserve(44);
  appendRiffWaveHeader(h, 36 + dataSize);
  appendFmtChunk(h, sampleRate, channels, bitsPerSample, 0);
  appendChunkHeader(h, "data", dataSize);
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

  size_t offset = 0;
  size_t available = 0;

  // 1st arrival: 10 bytes (< 12-byte RIFF/WAVE header) -> nothing consumed yet
  available += 10;
  DecodeResult res1 = decoder.decode(fileBytes.data() + offset, available - offset, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res1.error);
  EXPECT_EQ(res1.consumed, 0U);
  EXPECT_EQ(res1.pcmBytes, 0U);
  offset += res1.consumed;

  // 2nd arrival: +20 bytes (30 bytes total: 12 B RIFF/WAVE + 8 B "fmt " header + 10 B of 16 B fmt body)
  // Consumes 12 + 8 = 20 bytes, leaves the partial 10-byte fmt body for the next call
  available += 20;
  DecodeResult res2 = decoder.decode(fileBytes.data() + offset, available - offset, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res2.error);
  EXPECT_EQ(res2.consumed, 20U);
  EXPECT_EQ(res2.pcmBytes, 0U);
  offset += res2.consumed;

  // 3rd arrival: remaining 14 bytes of header + all 20 bytes of PCM
  available = fileBytes.size();
  DecodeResult res3 = decoder.decode(fileBytes.data() + offset, available - offset, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res3.error);
  EXPECT_EQ(offset + res3.consumed, fileBytes.size());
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
  EXPECT_EQ(
      std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + 8),
      std::vector<uint8_t>(pcmData.begin(), pcmData.begin() + 8));

  // Feed the remaining 8 bytes of PCM, but limit pcmMaxSize to 7 bytes (only 1 whole 4-byte frame fits)
  DecodeResult res2 = decoder.decode(pcmData.data() + 8, 8, pcmOut.data(), 7);
  EXPECT_FALSE(res2.error);
  EXPECT_EQ(res2.consumed, 4U);
  EXPECT_EQ(res2.pcmBytes, 4U);
  EXPECT_EQ(
      std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + 4),
      std::vector<uint8_t>(pcmData.begin() + 8, pcmData.begin() + 12));
}

TEST(WavDecoderTest, ExtendedFmtChunkAndOddSizedUnknownChunksBeforeData_SkipsExtraBytesAndPadding) {
  constexpr uint32_t kSampleRate = 44100;
  constexpr uint16_t kChannels = 2;
  constexpr uint16_t kBitsPerSample = 16;
  constexpr uint32_t kPcmSize = 32;

  std::vector<uint8_t> fileBytes;
  appendRiffWaveHeader(fileBytes, 500);

  // 1) "JUNK" chunk BEFORE "fmt " with even size (12 bytes)
  appendChunkHeader(fileBytes, "JUNK", 12);
  fileBytes.insert(fileBytes.end(), 12, 0xAA);

  // 2) Extended "fmt " chunk with odd size (16 + 3 = 19 bytes + 1 padding byte = 20 body bytes)
  appendFmtChunk(fileBytes, kSampleRate, kChannels, kBitsPerSample, 3);

  // 3) "LIST" chunk between "fmt " and "data" with odd size (13 bytes + 1 padding byte = 14 body bytes)
  appendChunkHeader(fileBytes, "LIST", 13);
  fileBytes.insert(fileBytes.end(), 13, 0xBB);
  fileBytes.push_back(0x00); // RIFF word-alignment padding byte

  // 4) "data" chunk
  appendChunkHeader(fileBytes, "data", kPcmSize);
  std::vector<uint8_t> expectedPcm(kPcmSize);
  for (size_t i = 0; i < kPcmSize; i++) {
    expectedPcm[i] = static_cast<uint8_t>(0x40 + i);
  }
  fileBytes.insert(fileBytes.end(), expectedPcm.begin(), expectedPcm.end());

  WavDecoder decoder;
  decoder.begin(fileBytes.size());
  std::vector<uint8_t> pcmOut(128, 0);

  DecodeResult res = decoder.decode(fileBytes.data(), fileBytes.size(), pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res.error);
  EXPECT_EQ(res.consumed, fileBytes.size());
  EXPECT_EQ(res.pcmBytes, kPcmSize);
  EXPECT_EQ(res.format.sampleRate, kSampleRate);
  EXPECT_EQ(res.format.channels, kChannels);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + res.pcmBytes), expectedPcm);
}

TEST(WavDecoderTest, TrailingChunksAndPartialFrameAtEndOfDataChunk_SkipsTrailingBytesWithoutPlayingThemAsPcm) {
  // Stereo 16-bit (blockAlign = 4), data chunk has 19 bytes:
  // 4 whole frames (16 bytes) + 3 trailing partial-frame bytes + 1 padding byte (since 19 is odd),
  // followed by a trailing "LIST" metadata chunk (10 bytes) after "data".
  constexpr uint32_t kSampleRate = 44100;
  constexpr uint16_t kChannels = 2;
  constexpr uint16_t kBitsPerSample = 16;
  constexpr uint32_t kWholePcmBytes = 16;
  constexpr uint32_t kRawDataChunkSize = 19; // 16 + 3 leftover bytes (odd -> +1 pad byte)

  std::vector<uint8_t> fileBytes = makeWavHeader(kSampleRate, kChannels, kBitsPerSample, kRawDataChunkSize);
  std::vector<uint8_t> expectedPcm(kWholePcmBytes);
  for (size_t i = 0; i < kWholePcmBytes; i++) {
    expectedPcm[i] = static_cast<uint8_t>(0x10 + i);
  }
  fileBytes.insert(fileBytes.end(), expectedPcm.begin(), expectedPcm.end());
  // 3 partial-frame bytes + 1 pad byte at the end of the data chunk
  fileBytes.insert(fileBytes.end(), {0xFE, 0xFE, 0xFE, 0x00});

  // Trailing "LIST" chunk after "data"
  appendChunkHeader(fileBytes, "LIST", 10);
  fileBytes.insert(fileBytes.end(), 10, 0xCC);

  WavDecoder decoder;
  decoder.begin(fileBytes.size());
  std::vector<uint8_t> pcmOut(128, 0);

  // 1st call: decodes the header and the 16 whole PCM bytes from the data chunk, then breaks
  DecodeResult res1 = decoder.decode(fileBytes.data(), fileBytes.size(), pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res1.error);
  EXPECT_EQ(res1.consumed, 44U + kWholePcmBytes);
  EXPECT_EQ(res1.pcmBytes, kWholePcmBytes);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + res1.pcmBytes), expectedPcm);

  // 2nd call with remaining bytes: skips the 3 partial-frame bytes + 1 pad byte + 18-byte trailing LIST chunk
  size_t remaining = fileBytes.size() - res1.consumed;
  DecodeResult res2 =
      decoder.decode(fileBytes.data() + res1.consumed, remaining, pcmOut.data(), pcmOut.size());
  EXPECT_FALSE(res2.error);
  EXPECT_EQ(res2.consumed, remaining);
  EXPECT_EQ(res2.pcmBytes, 0U);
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
    EXPECT_FALSE(decoder.isValid());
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
    EXPECT_FALSE(decoder.isValid());
    EXPECT_EQ(res.pcmBytes, 0U);
  }
}

TEST(WavDecoderTest, MalformedChunkOrderOrSize_ReportsErrorAndStaysInvalidUntilBegin) {
  std::vector<uint8_t> pcmOut(64, 0);

  // Case 1: "data" chunk before "fmt " chunk
  {
    std::vector<uint8_t> dataBeforeFmt;
    appendRiffWaveHeader(dataBeforeFmt, 100);
    appendChunkHeader(dataBeforeFmt, "data", 16);
    dataBeforeFmt.insert(dataBeforeFmt.end(), 16, 0x11);

    WavDecoder decoder;
    decoder.begin(dataBeforeFmt.size());
    DecodeResult res = decoder.decode(dataBeforeFmt.data(), dataBeforeFmt.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());

    // Subsequent decode() without begin() immediately returns error
    DecodeResult resAgain = decoder.decode(dataBeforeFmt.data(), dataBeforeFmt.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(resAgain.error);
  }

  // Case 2: "fmt " chunk smaller than 16 bytes
  {
    std::vector<uint8_t> tooSmallFmt;
    appendRiffWaveHeader(tooSmallFmt, 100);
    appendChunkHeader(tooSmallFmt, "fmt ", 12);
    tooSmallFmt.insert(tooSmallFmt.end(), 12, 0x11);

    WavDecoder decoder;
    decoder.begin(tooSmallFmt.size());
    DecodeResult res = decoder.decode(tooSmallFmt.data(), tooSmallFmt.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());
  }

  // Case 3: Duplicate "fmt " chunk in the same stream
  {
    std::vector<uint8_t> duplicateFmt;
    appendRiffWaveHeader(duplicateFmt, 100);
    appendFmtChunk(duplicateFmt, 44100, 2, 16, 0);
    appendFmtChunk(duplicateFmt, 44100, 2, 16, 0);

    WavDecoder decoder;
    decoder.begin(duplicateFmt.size());
    DecodeResult res = decoder.decode(duplicateFmt.data(), duplicateFmt.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());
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
  ASSERT_FALSE(decoder.isValid());

  // 2nd stream: begin() resets the decoder and decodes a valid 16 kHz mono WAV
  std::vector<uint8_t> validStream = makeWavHeader(16000, 1, 16, 8);
  std::vector<uint8_t> expectedPcm = {1, 2, 3, 4, 5, 6, 7, 8};
  validStream.insert(validStream.end(), expectedPcm.begin(), expectedPcm.end());

  decoder.begin(validStream.size());
  EXPECT_TRUE(decoder.isValid());
  DecodeResult goodRes = decoder.decode(validStream.data(), validStream.size(), pcmOut.data(), pcmOut.size());

  EXPECT_FALSE(goodRes.error);
  EXPECT_EQ(goodRes.consumed, 44U + 8U);
  EXPECT_EQ(goodRes.pcmBytes, 8U);
  EXPECT_EQ(goodRes.format.sampleRate, 16000U);
  EXPECT_EQ(goodRes.format.channels, 1U);
  EXPECT_EQ(std::vector<uint8_t>(pcmOut.begin(), pcmOut.begin() + 8), expectedPcm);
}

TEST(WavDecoderTest, EightBitUnsignedPcm_ConvertedToSixteenBitSignedPcm) {
  // 8-bit stereo WAV: 1 byte per sample (2 bytes per stereo frame -> blockAlign = 2, outBlockAlign = 4).
  // 8-bit unsigned samples: 128 -> 0 (silence), 0 -> -32768 (min), 255 -> +32512 (max), 192 -> +16384.
  const std::vector<uint8_t> rawSamples8 = {128, 0, 255, 192}; // 2 stereo frames (4 bytes input -> 8 bytes output)
  const std::vector<int16_t> expectedSamples16 = {0, -32768, 32512, 16384};

  std::vector<uint8_t> fileBytes = makeWavHeader(22050, 2, 8, static_cast<uint32_t>(rawSamples8.size()));
  fileBytes.insert(fileBytes.end(), rawSamples8.begin(), rawSamples8.end());

  WavDecoder decoder;
  decoder.begin(fileBytes.size());

  std::vector<int16_t> pcmOut16(16, 0);
  DecodeResult res = decoder.decode(
      fileBytes.data(), fileBytes.size(), reinterpret_cast<uint8_t*>(pcmOut16.data()), pcmOut16.size() * sizeof(int16_t));

  EXPECT_FALSE(res.error);
  EXPECT_EQ(res.consumed, 44U + 4U);
  EXPECT_EQ(res.pcmBytes, 8U); // 4 samples * 2 bytes
  EXPECT_EQ(res.format.bitsPerSample, 8U);
  EXPECT_EQ(std::vector<int16_t>(pcmOut16.begin(), pcmOut16.begin() + 4), expectedSamples16);
}

TEST(WavDecoderTest, TwentyFourBitAndThirtyTwoBitPcm_ConvertedToSixteenBitByTakingMostSignificantTwoBytes) {
  // 1) 24-bit stereo: 3 bytes per sample (little-endian: [LSB, MID, MSB]) -> upper 2 bytes [MID, MSB] form the int16_t
  {
    // Sample 0: 0x123456 (LSB=0x56, MID=0x34, MSB=0x12) -> int16_t 0x1234
    // Sample 1: 0xFE8099 (LSB=0x99, MID=0x80, MSB=0xFE) -> int16_t 0xFE80 (-384)
    const std::vector<uint8_t> rawSamples24 = {0x56, 0x34, 0x12, 0x99, 0x80, 0xFE};
    const std::vector<int16_t> expected16 = {0x1234, static_cast<int16_t>(0xFE80)};

    std::vector<uint8_t> fileBytes = makeWavHeader(48000, 2, 24, static_cast<uint32_t>(rawSamples24.size()));
    fileBytes.insert(fileBytes.end(), rawSamples24.begin(), rawSamples24.end());

    WavDecoder decoder;
    decoder.begin(fileBytes.size());
    std::vector<int16_t> pcmOut16(16, 0);
    DecodeResult res = decoder.decode(
        fileBytes.data(),
        fileBytes.size(),
        reinterpret_cast<uint8_t*>(pcmOut16.data()),
        pcmOut16.size() * sizeof(int16_t));

    EXPECT_FALSE(res.error);
    EXPECT_EQ(res.consumed, 44U + 6U);
    EXPECT_EQ(res.pcmBytes, 4U); // 1 stereo frame = 4 output bytes
    EXPECT_EQ(res.format.bitsPerSample, 24U);
    EXPECT_EQ(std::vector<int16_t>(pcmOut16.begin(), pcmOut16.begin() + 2), expected16);
  }

  // 2) 32-bit mono: 4 bytes per sample (little-endian: [B0, B1, B2, B3]) -> upper 2 bytes [B2, B3] form the int16_t
  {
    // Sample 0: 0x7FFF1122 -> int16_t 0x7FFF (32767)
    // Sample 1: 0x8000AABB -> int16_t 0x8000 (-32768)
    const std::vector<uint8_t> rawSamples32 = {0x22, 0x11, 0xFF, 0x7F, 0xBB, 0xAA, 0x00, 0x80};
    const std::vector<int16_t> expected16 = {32767, -32768};

    std::vector<uint8_t> fileBytes = makeWavHeader(48000, 1, 32, static_cast<uint32_t>(rawSamples32.size()));
    fileBytes.insert(fileBytes.end(), rawSamples32.begin(), rawSamples32.end());

    WavDecoder decoder;
    decoder.begin(fileBytes.size());
    std::vector<int16_t> pcmOut16(16, 0);
    DecodeResult res = decoder.decode(
        fileBytes.data(),
        fileBytes.size(),
        reinterpret_cast<uint8_t*>(pcmOut16.data()),
        pcmOut16.size() * sizeof(int16_t));

    EXPECT_FALSE(res.error);
    EXPECT_EQ(res.consumed, 44U + 8U);
    EXPECT_EQ(res.pcmBytes, 4U); // 2 mono samples = 4 output bytes
    EXPECT_EQ(res.format.bitsPerSample, 32U);
    EXPECT_EQ(std::vector<int16_t>(pcmOut16.begin(), pcmOut16.begin() + 2), expected16);
  }
}

TEST(WavDecoderTest, ThirtyTwoBitFloatPcm_ConvertedAndClampedToSixteenBitSignedPcm) {
  // IEEE float WAV (audioFormat = 3, bitsPerSample = 32):
  // 0.0f -> 0, 1.0f -> 32767, -1.0f -> -32768, 0.5f -> 16383, 1.5f (clip) -> 32767, -1.5f (clip) -> -32768
  const float inputFloats[6] = {0.0f, 1.0f, -1.0f, 0.5f, 1.5f, -1.5f};
  const std::vector<int16_t> expected16 = {0, 32767, -32768, 16383, 32767, -32768};

  std::vector<uint8_t> fileBytes = makeWavHeader(48000, 2, 32, sizeof(inputFloats));
  uint16_t floatAudioFormat = 3; // IEEE float
  std::memcpy(&fileBytes[20], &floatAudioFormat, 2);

  size_t dataOffset = fileBytes.size();
  fileBytes.resize(dataOffset + sizeof(inputFloats));
  std::memcpy(&fileBytes[dataOffset], inputFloats, sizeof(inputFloats));

  WavDecoder decoder;
  decoder.begin(fileBytes.size());
  std::vector<int16_t> pcmOut16(16, 0);
  DecodeResult res = decoder.decode(
      fileBytes.data(),
      fileBytes.size(),
      reinterpret_cast<uint8_t*>(pcmOut16.data()),
      pcmOut16.size() * sizeof(int16_t));

  EXPECT_FALSE(res.error);
  EXPECT_EQ(res.consumed, 44U + sizeof(inputFloats));
  EXPECT_EQ(res.pcmBytes, 6U * sizeof(int16_t));
  EXPECT_EQ(res.format.bitsPerSample, 32U);
  EXPECT_EQ(std::vector<int16_t>(pcmOut16.begin(), pcmOut16.begin() + 6), expected16);
}

TEST(WavDecoderTest, UnsupportedFmtParameters_ReportsError) {
  std::vector<uint8_t> pcmOut(64, 0);

  // Unsupported bitsPerSample (e.g. 12-bit)
  {
    std::vector<uint8_t> badBits = makeWavHeader(44100, 2, 12, 16);
    WavDecoder decoder;
    decoder.begin(badBits.size());
    DecodeResult res = decoder.decode(badBits.data(), badBits.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());
  }

  // Unsupported channel count (e.g. 6 channels)
  {
    std::vector<uint8_t> badChannels = makeWavHeader(44100, 6, 16, 16);
    WavDecoder decoder;
    decoder.begin(badChannels.size());
    DecodeResult res = decoder.decode(badChannels.data(), badChannels.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());
  }

  // IEEE float with non-32-bit sample width (e.g. audioFormat = 3, bitsPerSample = 16)
  {
    std::vector<uint8_t> badFloatBits = makeWavHeader(44100, 2, 16, 16);
    uint16_t floatFormat = 3;
    std::memcpy(&badFloatBits[20], &floatFormat, 2);

    WavDecoder decoder;
    decoder.begin(badFloatBits.size());
    DecodeResult res = decoder.decode(badFloatBits.data(), badFloatBits.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());
  }

  // Non-PCM / non-float audioFormat (e.g. 6 = A-law)
  {
    std::vector<uint8_t> badFormat = makeWavHeader(44100, 2, 16, 16);
    uint16_t alawFormat = 6;
    std::memcpy(&badFormat[20], &alawFormat, 2);

    WavDecoder decoder;
    decoder.begin(badFormat.size());
    DecodeResult res = decoder.decode(badFormat.data(), badFormat.size(), pcmOut.data(), pcmOut.size());
    EXPECT_TRUE(res.error);
    EXPECT_FALSE(decoder.isValid());
  }
}
