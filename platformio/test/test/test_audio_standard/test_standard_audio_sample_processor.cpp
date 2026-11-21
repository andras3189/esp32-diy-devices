#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "sampleProcessor/StandardAudioSampleProcessor.h"

namespace {
int16_t expectedVolumeScale(int16_t sample, uint16_t lutValue) {
  return static_cast<int16_t>((static_cast<int32_t>(sample) * lutValue) >> 16);
}
} // namespace

TEST(StandardAudioSampleProcessorTest, VolumeZero_SilencesAllPositiveAndNegativeSamples) {
  StandardAudioSampleProcessor processor(16384);
  std::vector<int16_t> samples = {32767, -32768, 12345, -12345, 1, -1, 0};
  size_t byteCount = samples.size() * sizeof(int16_t);

  // bytesPlayed > maxFade and bytesLeftToPlay == -1 -> no fade, pure volume scaling
  processor.processSamples(reinterpret_cast<uint8_t*>(samples.data()), byteCount, -1, 20000, 0, 2);

  for (int16_t s : samples) {
    EXPECT_EQ(s, 0);
  }
}

TEST(StandardAudioSampleProcessorTest, VolumeScalingWithoutFade_MatchesVolumeLutAndIncreasesMonotonically) {
  // Known entries from volumeLUT: vol 0 -> 0, vol 25 -> 4095, vol 50 -> 16383, vol 75 -> 36863, vol 100 -> 65535
  StandardAudioSampleProcessor processor(16384);
  constexpr int16_t kPosSample = 20000;
  constexpr int16_t kNegSample = -20000;

  struct VolumeCase {
    uint8_t volume;
    uint16_t lutValue;
  };
  const VolumeCase cases[] = {
      {0, 0},
      {25, 4095},
      {50, 16383},
      {75, 36863},
      {100, 65535},
  };

  int16_t prevPos = -1;
  int16_t prevNeg = 1;
  for (const auto& c : cases) {
    SCOPED_TRACE(::testing::Message() << "volume=" << static_cast<int>(c.volume));
    std::vector<int16_t> samples = {kPosSample, kNegSample};
    processor.processSamples(
        reinterpret_cast<uint8_t*>(samples.data()), samples.size() * sizeof(int16_t), -1, 20000, c.volume, 2);

    EXPECT_EQ(samples[0], expectedVolumeScale(kPosSample, c.lutValue));
    EXPECT_EQ(samples[1], expectedVolumeScale(kNegSample, c.lutValue));
    EXPECT_GT(samples[0], prevPos);
    EXPECT_LT(samples[1], prevNeg);
    prevPos = samples[0];
    prevNeg = samples[1];
  }
}

TEST(StandardAudioSampleProcessorTest, FadeInMono_StepsFadeCountByTwoBytesAfterEachSampleAndClampsAtMaxFade) {
  // Use a small power-of-2 maxFade (16 bytes = 8 mono samples, shiftAmount = 4) to verify every step up to and beyond maxFade
  constexpr size_t kMaxFade = 16;
  constexpr uint8_t kShift = 4;
  constexpr int16_t kInputSample = 16000;
  constexpr uint8_t kVolume = 100; // volumeLUT[100] = 65535
  const int16_t kScaledSample = expectedVolumeScale(kInputSample, 65535);

  StandardAudioSampleProcessor processor(kMaxFade);

  // 11 mono samples (22 bytes) starting at bytesPlayed = 0:
  // fadeCount starts at 0 and steps by +2 after each sample: 0, 2, 4, 6, 8, 10, 12, 14, 16, 16, 16
  std::vector<int16_t> samples(11, kInputSample);
  processor.processSamples(
      reinterpret_cast<uint8_t*>(samples.data()), samples.size() * sizeof(int16_t), -1, 0, kVolume, 1);

  const uint32_t expectedFadeCounts[11] = {0, 2, 4, 6, 8, 10, 12, 14, 16, 16, 16};
  for (size_t i = 0; i < samples.size(); i++) {
    SCOPED_TRACE(::testing::Message() << "sampleIndex=" << i);
    int16_t expected = static_cast<int16_t>((static_cast<int32_t>(kScaledSample) * expectedFadeCounts[i]) >> kShift);
    EXPECT_EQ(samples[i], expected);
  }
}

TEST(StandardAudioSampleProcessorTest, FadeInStereo_AppliesSameFadeCountToLeftAndRightChannelsInFrame) {
  // maxFade = 16 bytes (4 stereo frames, shiftAmount = 4)
  constexpr size_t kMaxFade = 16;
  constexpr uint8_t kShift = 4;
  constexpr int16_t kLeftInput = 16000;
  constexpr int16_t kRightInput = -12000;
  constexpr uint8_t kVolume = 100;
  const int16_t kScaledLeft = expectedVolumeScale(kLeftInput, 65535);
  const int16_t kScaledRight = expectedVolumeScale(kRightInput, 65535);

  StandardAudioSampleProcessor processor(kMaxFade);

  // 6 stereo frames (12 samples = 24 bytes) starting at bytesPlayed = 0:
  // Frame fadeCounts: 0, 4, 8, 12, 16, 16
  std::vector<int16_t> samples(12);
  for (size_t frame = 0; frame < 6; frame++) {
    samples[frame * 2] = kLeftInput;
    samples[frame * 2 + 1] = kRightInput;
  }

  processor.processSamples(
      reinterpret_cast<uint8_t*>(samples.data()), samples.size() * sizeof(int16_t), -1, 0, kVolume, 2);

  const uint32_t expectedFrameFadeCounts[6] = {0, 4, 8, 12, 16, 16};
  for (size_t frame = 0; frame < 6; frame++) {
    SCOPED_TRACE(::testing::Message() << "frame=" << frame);
    uint32_t fc = expectedFrameFadeCounts[frame];
    int16_t expectedLeft = static_cast<int16_t>((static_cast<int32_t>(kScaledLeft) * fc) >> kShift);
    int16_t expectedRight = static_cast<int16_t>((static_cast<int32_t>(kScaledRight) * fc) >> kShift);
    EXPECT_EQ(samples[frame * 2], expectedLeft);
    EXPECT_EQ(samples[frame * 2 + 1], expectedRight);
  }
}

TEST(StandardAudioSampleProcessorTest, FadeOutStereo_DecrementsFadeCountPerFrameAndClampsAtZero) {
  // maxFade = 16 bytes (shiftAmount = 4). Start fade-out with bytesLeftToPlay = 14 (not a multiple of 4 to test clamp to 0)
  constexpr size_t kMaxFade = 16;
  constexpr uint8_t kShift = 4;
  constexpr int16_t kInputSample = 16000;
  constexpr uint8_t kVolume = 100;
  const int16_t kScaledSample = expectedVolumeScale(kInputSample, 65535);

  StandardAudioSampleProcessor processor(kMaxFade);

  // 6 stereo frames (12 samples) starting at bytesLeftToPlay = 14:
  // Frame fadeCounts: 14, 10, 6, 2, 0 (since 2 < 4), 0
  std::vector<int16_t> samples(12, kInputSample);
  processor.processSamples(
      reinterpret_cast<uint8_t*>(samples.data()), samples.size() * sizeof(int16_t), 14, 50000, kVolume, 2);

  const uint32_t expectedFrameFadeCounts[6] = {14, 10, 6, 2, 0, 0};
  for (size_t frame = 0; frame < 6; frame++) {
    SCOPED_TRACE(::testing::Message() << "frame=" << frame);
    uint32_t fc = expectedFrameFadeCounts[frame];
    int16_t expected = static_cast<int16_t>((static_cast<int32_t>(kScaledSample) * fc) >> kShift);
    EXPECT_EQ(samples[frame * 2], expected);
    EXPECT_EQ(samples[frame * 2 + 1], expected);
  }
}

TEST(StandardAudioSampleProcessorTest, FadeOutTakesPrecedenceWhenStoppedDuringFadeIn) {
  // Both bytesPlayed <= maxFade and bytesLeftToPlay <= maxFade: fade-out branch must win and ramp down to 0
  constexpr size_t kMaxFade = 16;
  constexpr uint8_t kShift = 4;
  constexpr int16_t kInputSample = 16000;
  constexpr uint8_t kVolume = 100;
  const int16_t kScaledSample = expectedVolumeScale(kInputSample, 65535);

  StandardAudioSampleProcessor processor(kMaxFade);

  // bytesPlayed = 8, bytesLeftToPlay = 8, stereo (3 frames): fadeCounts must decrease (8 -> 4 -> 0), not increase
  std::vector<int16_t> samples(6, kInputSample);
  processor.processSamples(
      reinterpret_cast<uint8_t*>(samples.data()), samples.size() * sizeof(int16_t), 8, 8, kVolume, 2);

  const uint32_t expectedFrameFadeCounts[3] = {8, 4, 0};
  for (size_t frame = 0; frame < 3; frame++) {
    int16_t expected =
        static_cast<int16_t>((static_cast<int32_t>(kScaledSample) * expectedFrameFadeCounts[frame]) >> kShift);
    EXPECT_EQ(samples[frame * 2], expected);
    EXPECT_EQ(samples[frame * 2 + 1], expected);
  }
}

TEST(StandardAudioSampleProcessorTest, SetMaxFade_UpdatesShiftAmountForAllSupportedFadeSizes) {
  // When bytesPlayed == maxFade, fadeIn is active with fadeCount == maxFade,
  // so (scaleSample * maxFade) >> shiftAmount must equal scaleSample (full volume without attenuation)
  constexpr int16_t kInputSample = 24000;
  constexpr uint8_t kVolume = 80; // volumeLUT[80] = 41942
  const int16_t kExpectedFull = expectedVolumeScale(kInputSample, 41942);
  const int16_t kExpectedHalf = static_cast<int16_t>(kExpectedFull / 2);

  const size_t maxFadeSizes[] = {2048, 4096, 8192, 16384, 32768};
  StandardAudioSampleProcessor processor;

  for (size_t maxFade : maxFadeSizes) {
    SCOPED_TRACE(::testing::Message() << "maxFade=" << maxFade);
    processor.setMaxFade(maxFade);

    // At bytesPlayed == maxFade -> 100% of scaled sample
    std::vector<int16_t> fullFrame = {kInputSample, kInputSample};
    processor.processSamples(
        reinterpret_cast<uint8_t*>(fullFrame.data()),
        fullFrame.size() * sizeof(int16_t),
        -1,
        static_cast<int>(maxFade),
        kVolume,
        2);
    EXPECT_EQ(fullFrame[0], kExpectedFull);
    EXPECT_EQ(fullFrame[1], kExpectedFull);

    // At bytesPlayed == maxFade / 2 -> 50% of scaled sample
    std::vector<int16_t> halfFrame = {kInputSample, kInputSample};
    processor.processSamples(
        reinterpret_cast<uint8_t*>(halfFrame.data()),
        halfFrame.size() * sizeof(int16_t),
        -1,
        static_cast<int>(maxFade / 2),
        kVolume,
        2);
    EXPECT_EQ(halfFrame[0], kExpectedHalf);
    EXPECT_EQ(halfFrame[1], kExpectedHalf);
  }
}
