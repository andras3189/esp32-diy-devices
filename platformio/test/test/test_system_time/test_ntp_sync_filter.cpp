#include <gtest/gtest.h>

#include <cstdint>

#include "NtpSyncFilter.h"

namespace {

constexpr int64_t kSecondUs = 1000000LL;
constexpr int64_t kBaseOffsetUs = 1768478400LL * kSecondUs; // ~2026 epoch offset vs. boot time
constexpr int64_t kGoodRttUs = 4000;

NtpSample sample(int64_t localUs, int64_t offsetUs, int64_t rttUs) {
  NtpSample s;
  s.localUs = localUs;
  s.offsetUs = offsetUs;
  s.rttUs = rttUs;
  return s;
}

// Feeds n good samples, 60 s apart, starting at localUs. Returns the time of the last sample.
int64_t feedGoodSamples(NtpSyncFilter& filter, int64_t localUs, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    localUs += 60 * kSecondUs;
    filter.addSample(sample(localUs, kBaseOffsetUs, kGoodRttUs));
  }
  return localUs;
}

} // namespace

TEST(NtpSyncFilterTest, FirstSample_IsAcceptedAndCreatesModel) {
  NtpSyncFilter filter;
  EXPECT_FALSE(filter.hasModel());
  EXPECT_EQ(filter.getMinRttUs(), INT64_MAX);

  EXPECT_EQ(filter.addSample(sample(kSecondUs, kBaseOffsetUs, 50000)), NtpFilterDecision::ACCEPTED_INITIAL);

  EXPECT_TRUE(filter.hasModel());
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);
  EXPECT_EQ(filter.getLastAcceptLocalUs(), kSecondUs);
  EXPECT_EQ(filter.getMinRttUs(), 50000);
}

TEST(NtpSyncFilterTest, ConsistentSampleWithinDriftTolerance_IsAccepted) {
  NtpSyncFilter filter;
  filter.addSample(sample(0, kBaseOffsetUs, kGoodRttUs));

  // 60 s later: tolerance = 3 ms + 30 ppm * 60 s = 4.8 ms
  EXPECT_EQ(filter.addSample(sample(60 * kSecondUs, kBaseOffsetUs + 4500, kGoodRttUs + 2000)),
            NtpFilterDecision::ACCEPTED);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs + 4500);
  EXPECT_EQ(filter.getLastAcceptLocalUs(), 60 * kSecondUs);
}

TEST(NtpSyncFilterTest, HighRttSample_IsRejectedAndModelUnchanged) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 3);

  // Asymmetric delay (e.g. Wi-Fi power save / scan): rtt 300 ms, offset shifted by 150 ms
  EXPECT_EQ(filter.addSample(sample(t + 10 * kSecondUs, kBaseOffsetUs + 150000, 300000)),
            NtpFilterDecision::REJECTED_RTT);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);
  EXPECT_EQ(filter.getLastAcceptLocalUs(), t);

  // RTT exactly at the margin is still accepted
  EXPECT_EQ(filter.addSample(sample(t + 20 * kSecondUs, kBaseOffsetUs + 1000, kGoodRttUs + NtpSyncFilter::RTT_MARGIN_US)),
            NtpFilterDecision::ACCEPTED);
}

TEST(NtpSyncFilterTest, PermanentlyHigherRtt_IsAcceptedOnceTheWindowRollsOver) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, NtpSyncFilter::RTT_WINDOW_SIZE);

  // Path changed (e.g. roamed to a farther AP): symmetric but 20 ms rtt from now on
  constexpr int64_t kNewRttUs = 20000;
  for (uint8_t i = 1; i < NtpSyncFilter::RTT_WINDOW_SIZE; ++i) {
    t += 10 * kSecondUs;
    EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs, kNewRttUs)), NtpFilterDecision::REJECTED_RTT) << "i=" << int(i);
  }

  t += 10 * kSecondUs;
  EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs + 500, kNewRttUs)), NtpFilterDecision::ACCEPTED);
  EXPECT_EQ(filter.getMinRttUs(), kNewRttUs);
}

TEST(NtpSyncFilterTest, AsymmetricSamplesAfterWindowFilledWithNoise_AreRejectedByOffsetGate) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 3);

  // Long noisy period: every burst has ~100 ms rtt with 40 ms asymmetry error
  int acceptedCount = 0;
  for (int i = 0; i < 20; ++i) {
    t += 10 * kSecondUs;
    NtpFilterDecision d = filter.addSample(sample(t, kBaseOffsetUs + 40000 + (i % 2) * 5000, 100000));
    if (d == NtpFilterDecision::ACCEPTED || d == NtpFilterDecision::ACCEPTED_STEP) {
      acceptedCount++;
    }
  }

  EXPECT_EQ(acceptedCount, 0);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);
}

TEST(NtpSyncFilterTest, LongConsistentAsymmetricDelay_DoesNotCauseStep) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 3);

  // E.g. a long download saturating the downlink queue: stable 60 ms extra delay in one direction
  for (int i = 0; i < 30; ++i) {
    t += 10 * kSecondUs;
    NtpFilterDecision d = filter.addSample(sample(t, kBaseOffsetUs - 30000, kGoodRttUs + 60000));
    EXPECT_TRUE(d == NtpFilterDecision::REJECTED_RTT || d == NtpFilterDecision::REJECTED_OFFSET) << "i=" << i;
  }
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);

  // Back to normal: accepted again
  t += 10 * kSecondUs;
  EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs + 1000, kGoodRttUs)), NtpFilterDecision::ACCEPTED);
}

TEST(NtpSyncFilterTest, Reset_ForgetsModelAndNextSampleIsInitial) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 3);

  filter.reset();
  EXPECT_FALSE(filter.hasModel());
  EXPECT_EQ(filter.getMinRttUs(), INT64_MAX);

  EXPECT_EQ(filter.addSample(sample(t + kSecondUs, kBaseOffsetUs + 500000, 9000)), NtpFilterDecision::ACCEPTED_INITIAL);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs + 500000);
}

TEST(NtpSyncFilterTest, ConsistentOffsetJump_IsAcceptedAfterStepConfirmation) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 3);
  constexpr int64_t kJumpUs = 250000; // server time stepped by 250 ms

  for (uint8_t i = 1; i < NtpSyncFilter::STEP_CONFIRM_COUNT; ++i) {
    t += 10 * kSecondUs;
    EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs + kJumpUs + i * 500, kGoodRttUs)), NtpFilterDecision::REJECTED_OFFSET);
    EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);
  }

  // A noisy sample in between does not break the confirmation sequence
  t += 10 * kSecondUs;
  EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs, 200000)), NtpFilterDecision::REJECTED_RTT);

  t += 10 * kSecondUs;
  EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs + kJumpUs, kGoodRttUs)), NtpFilterDecision::ACCEPTED_STEP);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs + kJumpUs);
}

TEST(NtpSyncFilterTest, InconsistentOffsetOutliers_DoNotCauseStep) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 3);

  const int64_t outliers[] = {50000, -40000, 80000, 50000, -60000, 20000};
  for (int64_t outlier : outliers) {
    t += 10 * kSecondUs;
    EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs + outlier, kGoodRttUs)), NtpFilterDecision::REJECTED_OFFSET);
  }
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);
}

TEST(NtpSyncFilterTest, OffsetTolerance_GrowsWithTimeSinceLastAcceptedSample) {
  NtpSyncFilter filter;
  filter.addSample(sample(0, kBaseOffsetUs, kGoodRttUs));

  // 10 s later: tolerance = 3 ms + 0.3 ms -> 10 ms difference rejected
  EXPECT_EQ(filter.addSample(sample(10 * kSecondUs, kBaseOffsetUs + 10000, kGoodRttUs)), NtpFilterDecision::REJECTED_OFFSET);

  // 1000 s later (e.g. long outage): tolerance = 3 ms + 30 ms -> 25 ms difference accepted
  EXPECT_EQ(filter.addSample(sample(1000 * kSecondUs, kBaseOffsetUs + 25000, kGoodRttUs)), NtpFilterDecision::ACCEPTED);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs + 25000);
}

TEST(NtpSyncFilterTest, ResetRttWindow_KeepsModelButAcceptsNewRttBaseline) {
  NtpSyncFilter filter;
  int64_t t = feedGoodSamples(filter, 0, 4);

  filter.resetRttWindow();
  EXPECT_TRUE(filter.hasModel());
  EXPECT_EQ(filter.getMinRttUs(), INT64_MAX);

  t += 10 * kSecondUs;
  EXPECT_EQ(filter.addSample(sample(t, kBaseOffsetUs + 1000, 30000)), NtpFilterDecision::ACCEPTED);
  EXPECT_EQ(filter.getMinRttUs(), 30000);
}

TEST(NtpSyncFilterTest, BadInitialSample_IsCorrectedByStepConfirmation) {
  NtpSyncFilter filter;
  // First burst during noise: 120 ms asymmetry error, accepted because there is no model yet
  filter.addSample(sample(0, kBaseOffsetUs + 120000, 250000));

  int64_t t = 0;
  NtpFilterDecision last = NtpFilterDecision::REJECTED_RTT;
  for (uint8_t i = 0; i < NtpSyncFilter::STEP_CONFIRM_COUNT; ++i) {
    t += 10 * kSecondUs;
    last = filter.addSample(sample(t, kBaseOffsetUs, kGoodRttUs));
  }

  EXPECT_EQ(last, NtpFilterDecision::ACCEPTED_STEP);
  EXPECT_EQ(filter.getOffsetUs(), kBaseOffsetUs);
}
