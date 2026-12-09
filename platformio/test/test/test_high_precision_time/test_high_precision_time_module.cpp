#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "FakeTimeProvider.h"
#include "HighPrecisionTimeTelemetryCollector.h"
#include "MockLogger.h"
#include "MockPreferencesStorage.h"
#include "TestableHighPrecisionTimeModule.h"

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::HasSubstr;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnArg;
using ::testing::StrEq;

namespace {

using Exchange = TestableHighPrecisionTimeModule::Exchange;
using Sync = HighPrecisionTimeModule;

constexpr const char* kServerHost = "ntp.local";
constexpr uint32_t kServerIp = 0x0A01A8C0U; // 192.168.1.10 in network byte order (little-endian host)

// 2026-01-15 12:00:00 UTC in microseconds
constexpr int64_t kWinter2026Us = 1768478400LL * 1000000LL;

// Simulated server clock = client monotonic clock + kServerOffsetUs
constexpr int64_t kServerOffsetUs = kWinter2026Us + 123456LL;

// NTP fraction rounding introduces ~1 us error per timestamp
constexpr double kOffsetPrecisionUs = 2.0;

class HighPrecisionTimeModuleTest : public ::testing::Test {
protected:
  void SetUp() override {
    ON_CALL(mockPreferences, begin(_, _)).WillByDefault(Return(true));
    ON_CALL(mockPreferences, getBytes(_, _, _)).WillByDefault(Return(0));
    ON_CALL(mockPreferences, getUInt(_, _)).WillByDefault(ReturnArg<1>());
    ON_CALL(mockPreferences, getUChar(_, _)).WillByDefault(ReturnArg<1>());
  }

  void setPrefString(const char* key, const std::string& value) {
    ON_CALL(mockPreferences, getBytes(StrEq(key), _, _))
        .WillByDefault([value](const char*, void* buf, size_t maxLen) -> size_t {
          size_t toCopy = value.size() < maxLen ? value.size() : maxLen;
          std::memcpy(buf, value.data(), toCopy);
          return toCopy;
        });
  }

  void configure(bool enabled, const std::string& server) {
    ON_CALL(mockPreferences, getUChar(StrEq("hpEnabled"), _)).WillByDefault(Return(enabled ? 1 : 0));
    if (!server.empty()) {
      setPrefString("hpServer", server);
    }
  }

  // Enabled sync with a reachable server replying symmetrically (rtt = 4 ms)
  void setupRunning(TestableHighPrecisionTimeModule& sync) {
    configure(true, kServerHost);
    sync.setDnsMapping(kServerHost, kServerIp);
    sync.setServerOffsetUs(kServerOffsetUs);
    sync.setDefaultExchange(Exchange::reply(2000, 2000));
    sync.setup(false);
  }

  void runAcceptedSyncs(TestableHighPrecisionTimeModule& sync, uint8_t count) {
    for (uint8_t i = 0; i < count; ++i) {
      sync.runSyncIteration();
      fakeTime.advanceTime(Sync::FAST_SYNC_INTERVAL_MS);
    }
  }

  int64_t getOffsetOrFail(TestableHighPrecisionTimeModule& sync) {
    int64_t offsetUs = 0;
    EXPECT_TRUE(sync.getEpochOffsetUs(offsetUs));
    return offsetUs;
  }

  std::string telemetryJson(const HighPrecisionTimeModule& sync) {
    HighPrecisionTimeTelemetryCollector collector(sync);
    JsonDocument doc;
    collector.getTelemetry(doc);
    std::string json;
    serializeJson(doc, json);
    return json;
  }

  NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
};

} // namespace

// ============================================================================
// 1. NTP timestamp decoding (including 2036 Era 1 rollover)
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, NtpTimestampCodec_FullServerTimestampDecodesToMicrosecondPrecision) {
  constexpr int64_t kExactUs = kWinter2026Us + 123456LL;
  uint8_t buf[8] = {0};
  TestableHighPrecisionTimeModule::encodeFullNtpTimestamp(kExactUs, buf);

  EXPECT_NEAR(static_cast<double>(TestableHighPrecisionTimeModule::ntpBytesToUnixUs(buf)), static_cast<double>(kExactUs), 1.0);
}

TEST_F(HighPrecisionTimeModuleTest, NtpTimestampCodec_HandlesPost2036Era1RolloverCorrectly) {
  // 2040-06-01 00:00:00 UTC = 2222121600 Unix seconds (past 2036-02-07 NTP 32-bit rollover)
  constexpr int64_t kYear2040Us = 2222121600LL * 1000000LL + 750000LL;
  uint8_t buf[8] = {0};
  TestableHighPrecisionTimeModule::encodeFullNtpTimestamp(kYear2040Us, buf);

  // MSB must be 0 after the 2036 rollover
  EXPECT_EQ(buf[0] & 0x80U, 0U);

  int64_t decodedUs = TestableHighPrecisionTimeModule::ntpBytesToUnixUs(buf);
  EXPECT_NEAR(static_cast<double>(decodedUs), static_cast<double>(kYear2040Us), 1.0);
}

// ============================================================================
// 2. Setup
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, Setup_DisabledByDefault_DoesNotStartTheSyncTask) {
  setPrefString("hpServer", kServerHost);
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);

  EXPECT_CALL(mockPreferences, begin(StrEq("ntp"), true)).WillOnce(Return(true));
  EXPECT_CALL(mockPreferences, end()).Times(1);
  sync.setup(false);

  EXPECT_EQ(sync.getSyncTaskStartCount(), 0);
  EXPECT_FALSE(sync.isRunning());
  unsigned long nextSyncMs = 0;
  EXPECT_FALSE(sync.getNextSyncInMs(nextSyncMs));
}

TEST_F(HighPrecisionTimeModuleTest, Setup_EnabledWithoutServer_DoesNotStartTheSyncTask) {
  configure(true, "");
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  sync.setup(false);

  EXPECT_EQ(sync.getSyncTaskStartCount(), 0);
  EXPECT_FALSE(sync.isRunning());
}

TEST_F(HighPrecisionTimeModuleTest, Setup_EnabledWithServer_StartsTheSyncTask) {
  configure(true, kServerHost);
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  sync.setup(false);

  EXPECT_EQ(sync.getSyncTaskStartCount(), 1);
  EXPECT_TRUE(sync.isRunning());
  EXPECT_STREQ(sync.getServer(), kServerHost);
}

TEST_F(HighPrecisionTimeModuleTest, Setup_InApMode_DoesNotStartTheSyncTask) {
  configure(true, kServerHost);
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  sync.setup(true);

  EXPECT_EQ(sync.getSyncTaskStartCount(), 0);
  EXPECT_FALSE(sync.isRunning());
}

// ============================================================================
// 3. Burst: requests, timing, minimum-RTT sample selection
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, Burst_SendsFiveNtpv4RequestsWithUniqueNoncesAndPicksMinimumRttSample) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  // Only the symmetric 2 ms + 2 ms sample gives the true offset; the others are asymmetric
  sync.enqueueExchange(Exchange::reply(30000, 2000));
  sync.enqueueExchange(Exchange::reply(2000, 40000));
  sync.enqueueExchange(Exchange::reply(2000, 2000));
  sync.enqueueExchange(Exchange::reply(9000, 3000));
  sync.enqueueExchange(Exchange::reply(5000, 5000));

  sync.runSyncIteration();

  const auto& sent = sync.getSentPackets();
  ASSERT_EQ(sent.size(), Sync::SAMPLES_PER_SYNC);
  std::set<std::vector<uint8_t>> nonces;
  for (const auto& packet : sent) {
    ASSERT_EQ(packet.data.size(), Sync::NTP_PACKET_SIZE);
    EXPECT_EQ(packet.data[0], 0x23); // LI=0, VN=4, Mode=3
    EXPECT_EQ(packet.targetIp, kServerIp);
    nonces.insert(std::vector<uint8_t>(packet.data.begin() + 40, packet.data.end()));
  }
  EXPECT_EQ(nonces.size(), sent.size());

  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(sync)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
  ASSERT_TRUE(sync.hasLastSyncRtt());
  EXPECT_NEAR(static_cast<double>(sync.getLastSyncRttUs()), 4000.0, kOffsetPrecisionUs);
  EXPECT_FALSE(sync.isSocketOpen());
}

TEST_F(HighPrecisionTimeModuleTest, Burst_WaitsSampleGapBetweenRequests) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  sync.runSyncIteration();

  const auto& sent = sync.getSentPackets();
  ASSERT_EQ(sent.size(), Sync::SAMPLES_PER_SYNC);
  for (size_t i = 1; i < sent.size(); ++i) {
    EXPECT_GE(sent[i].t1Us - sent[i - 1].t1Us, static_cast<int64_t>(Sync::SAMPLE_GAP_MS) * 1000LL);
  }
}

TEST_F(HighPrecisionTimeModuleTest, Burst_WhenFourSamplesTimeOutAndOneSucceeds_SyncsFromSingleReply) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  sync.enqueueExchanges(Exchange::noReply(), 3);
  sync.enqueueExchange(Exchange::reply(3000, 3000));
  sync.enqueueExchange(Exchange::noReply());

  sync.runSyncIteration();

  EXPECT_EQ(sync.getSentPackets().size(), Sync::SAMPLES_PER_SYNC);
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(sync)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
  EXPECT_NEAR(static_cast<double>(sync.getLastSyncRttUs()), 6000.0, kOffsetPrecisionUs);
}

// ============================================================================
// 4. Packet validation
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, PacketValidation_SkipsShortAndStalePacketsWithinTheSameSample) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  sync.setDefaultExchange(Exchange::noReply());

  std::vector<uint8_t> unrelatedRequest(Sync::NTP_PACKET_SIZE, 0xAB);
  sync.enqueueExchange(Exchange::raw(std::vector<uint8_t>(20, 0x24)));
  sync.enqueueExchange(Exchange::raw(
      TestableHighPrecisionTimeModule::buildServerReply(unrelatedRequest, kServerOffsetUs, kServerOffsetUs + 100)));
  sync.enqueueExchange(Exchange::reply(2500, 2500));

  sync.runSyncIteration();

  EXPECT_EQ(sync.getSentPackets().size(), Sync::SAMPLES_PER_SYNC);
  ASSERT_TRUE(sync.getFilter().hasModel());
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(sync)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
  EXPECT_NEAR(static_cast<double>(sync.getLastSyncRttUs()), 5000.0, kOffsetPrecisionUs);
}

TEST_F(HighPrecisionTimeModuleTest, PacketValidation_RejectsNonServerModeKissOfDeathAndUnsynchronizedReplies) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  sync.setDefaultExchange(Exchange::noReply());

  Exchange broadcastMode = Exchange::reply(1000, 1000);
  broadcastMode.mode = 5;
  Exchange kissOfDeath = Exchange::reply(1000, 1000);
  kissOfDeath.stratum = 0;
  Exchange unsynchronized = Exchange::reply(1000, 1000);
  unsynchronized.li = 3;
  Exchange invalidStratum = Exchange::reply(1000, 1000);
  invalidStratum.stratum = 16;

  sync.enqueueExchange(broadcastMode);
  sync.enqueueExchange(kissOfDeath);
  sync.enqueueExchange(unsynchronized);
  sync.enqueueExchange(invalidStratum);
  sync.enqueueExchange(Exchange::reply(4000, 4000)); // the only valid one

  sync.runSyncIteration();

  EXPECT_NEAR(static_cast<double>(sync.getLastSyncRttUs()), 8000.0, kOffsetPrecisionUs);
}

// ============================================================================
// 5. Failures and schedule
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, Failure_WhenServerDoesNotReply_RetriesFastThenBacksOff) {
  configure(true, kServerHost);
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  sync.setDnsMapping(kServerHost, kServerIp);
  sync.setDefaultExchange(Exchange::noReply());
  sync.setup(false);

  for (uint8_t i = 0; i < Sync::MAX_FAST_FAILURE_RETRIES; ++i) {
    EXPECT_EQ(sync.runSyncIteration(), Sync::FAILURE_RETRY_MS) << "i=" << int(i);
  }
  EXPECT_EQ(sync.runSyncIteration(), Sync::FAILURE_BACKOFF_MS);

  int64_t offsetUs = 0;
  EXPECT_FALSE(sync.getEpochOffsetUs(offsetUs));
  EXPECT_FALSE(sync.hasLastSyncRtt());
}

TEST_F(HighPrecisionTimeModuleTest, Failure_WhenServerCannotBeResolved_SendsNothing) {
  configure(true, "unresolvable.example.com");
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  sync.setDefaultExchange(Exchange::reply(2000, 2000));
  sync.setup(false);

  EXPECT_EQ(sync.runSyncIteration(), Sync::FAILURE_RETRY_MS);
  EXPECT_EQ(sync.getResolveCallCount(), 1);
  EXPECT_TRUE(sync.getSentPackets().empty());
}

TEST_F(HighPrecisionTimeModuleTest, Failure_WhenSocketCannotBeOpened_ReportsFailure) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  sync.setOpenSocketResult(false);

  EXPECT_EQ(sync.runSyncIteration(), Sync::FAILURE_RETRY_MS);
  EXPECT_TRUE(sync.getSentPackets().empty());
}

TEST_F(HighPrecisionTimeModuleTest, FailureLog_LogsOnlyTheFirstFailureOfASeries) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  sync.setDefaultExchange(Exchange::noReply());
  EXPECT_CALL(mockLogger, log(_, _)).Times(AnyNumber());
  EXPECT_CALL(mockLogger, log(LogLevel::WARN, HasSubstr("NTP no reply from ntp.local"))).Times(1);

  for (uint8_t i = 0; i < Sync::MAX_FAST_FAILURE_RETRIES + 2; ++i) {
    sync.runSyncIteration();
  }
}

TEST_F(HighPrecisionTimeModuleTest, FailureLog_SocketFailureIsLoggedOnceOnErrorLevel) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  sync.setOpenSocketResult(false);
  EXPECT_CALL(mockLogger, log(_, _)).Times(AnyNumber());
  EXPECT_CALL(mockLogger, log(LogLevel::ERROR, HasSubstr("NTP socket open failed"))).Times(1);

  sync.runSyncIteration();
  sync.runSyncIteration();
}

TEST_F(HighPrecisionTimeModuleTest, FailureLog_LogsRecoveryThenTheNextSeriesAgain) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  EXPECT_CALL(mockLogger, log(_, _)).Times(AnyNumber());
  EXPECT_CALL(mockLogger, log(LogLevel::WARN, HasSubstr("NTP no reply"))).Times(2);
  EXPECT_CALL(mockLogger, log(LogLevel::INFO, HasSubstr("NTP recovered"))).Times(1);

  runAcceptedSyncs(sync, 1); // no recovery line without a previous failure
  sync.setDefaultExchange(Exchange::noReply());
  sync.runSyncIteration();
  sync.runSyncIteration();
  sync.setDefaultExchange(Exchange::reply(2000, 2000));
  sync.runSyncIteration();
  sync.runSyncIteration();
  sync.setDefaultExchange(Exchange::noReply());
  sync.runSyncIteration();
}

TEST_F(HighPrecisionTimeModuleTest, Schedule_UsesFastIntervalForFirstAcceptedSyncsThenNormalInterval) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  for (uint8_t i = 1; i < Sync::FAST_SYNC_ACCEPT_COUNT; ++i) {
    EXPECT_EQ(sync.runSyncIteration(), Sync::FAST_SYNC_INTERVAL_MS) << "i=" << int(i);
    fakeTime.advanceTime(Sync::FAST_SYNC_INTERVAL_MS);
  }
  EXPECT_EQ(sync.runSyncIteration(), Sync::SYNC_INTERVAL_MS);
  fakeTime.advanceTime(Sync::SYNC_INTERVAL_MS);
  EXPECT_EQ(sync.runSyncIteration(), Sync::SYNC_INTERVAL_MS);
}

TEST_F(HighPrecisionTimeModuleTest, Schedule_RejectedBurstKeepsOffsetAndRetriesWithFastInterval) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  runAcceptedSyncs(sync, Sync::FAST_SYNC_ACCEPT_COUNT);
  int64_t offsetBeforeUs = getOffsetOrFail(sync);

  // Noisy period: every sample has a large one-way (downlink) delay -> offset error up to -100 ms
  sync.enqueueExchanges(Exchange::reply(2000, 200000), Sync::SAMPLES_PER_SYNC);

  EXPECT_EQ(sync.runSyncIteration(), Sync::FAST_SYNC_INTERVAL_MS);
  EXPECT_EQ(getOffsetOrFail(sync), offsetBeforeUs);
  EXPECT_NEAR(static_cast<double>(sync.getLastSyncRttUs()), 202000.0, kOffsetPrecisionUs); // reported even if rejected
}

TEST_F(HighPrecisionTimeModuleTest, Outage_AfterReconnectHigherRttPathIsAcceptedImmediately) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  runAcceptedSyncs(sync, Sync::FAST_SYNC_ACCEPT_COUNT);

  // Wi-Fi outage: two failed bursts
  sync.setDefaultExchange(Exchange::noReply());
  sync.runSyncIteration();
  sync.runSyncIteration();

  // Reconnected through a farther AP: symmetric 15 ms + 15 ms and the clock drifted 2 ms meanwhile
  sync.setServerOffsetUs(kServerOffsetUs + 2000);
  sync.setDefaultExchange(Exchange::reply(15000, 15000));
  sync.runSyncIteration();

  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(sync)), static_cast<double>(kServerOffsetUs + 2000), kOffsetPrecisionUs);
}

// ============================================================================
// 6. SyncClock offset
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, EpochOffset_UnavailableUntilFirstAcceptedSyncEvenIfSystemTimeIsValid) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  // System time set by the built-in SNTP is never used as offset source
  fakeTime.setCurrentUs(fakeTime.monotonicUs() + kServerOffsetUs + 300000);
  int64_t offsetUs = 0;
  EXPECT_FALSE(sync.getEpochOffsetUs(offsetUs));

  sync.runSyncIteration();
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(sync)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
}

TEST_F(HighPrecisionTimeModuleTest, EpochOffset_IsIndependentOfSystemTimeChanges) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  sync.runSyncIteration();
  int64_t offsetUs = getOffsetOrFail(sync);

  // Built-in SNTP steps the system clock (e.g. 300 ms off on a noisy device): the offset is unaffected
  fakeTime.setCurrentUs(kServerOffsetUs + fakeTime.monotonicUs() + 300000);
  fakeTime.advanceTime(5000);

  EXPECT_EQ(getOffsetOrFail(sync), offsetUs);
}

// ============================================================================
// 7. Telemetry and sync info
// ============================================================================

TEST_F(HighPrecisionTimeModuleTest, Telemetry_OmitsRttAndTdBeforeFirstReplyAndWhenDisabled) {
  TestableHighPrecisionTimeModule disabled(mockPreferences, fakeTime, mockLogger);
  disabled.setup(false);
  EXPECT_EQ(telemetryJson(disabled), "null");

  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);
  EXPECT_EQ(telemetryJson(sync), "null");
}

TEST_F(HighPrecisionTimeModuleTest, Telemetry_ReportsRttAfterFirstSyncThenRttAndOffsetChangeWithTwoDecimals) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  sync.runSyncIteration();
  EXPECT_EQ(telemetryJson(sync), "{\"rtt\":4.00}");

  // Clock drifted 1.234 ms until the next sync
  fakeTime.advanceTime(Sync::FAST_SYNC_INTERVAL_MS);
  sync.setServerOffsetUs(kServerOffsetUs + 1234);
  sync.setDefaultExchange(Exchange::reply(2600, 2600));
  sync.runSyncIteration();

  EXPECT_EQ(telemetryJson(sync), "{\"rtt\":5.20,\"td\":1.23}");
}

TEST_F(HighPrecisionTimeModuleTest, SyncInfo_TracksLastSuccessServerAndNextSyncCountdown) {
  TestableHighPrecisionTimeModule sync(mockPreferences, fakeTime, mockLogger);
  setupRunning(sync);

  unsigned long nextSyncMs = 12345;
  EXPECT_FALSE(sync.hasLastSuccessSync());
  EXPECT_FALSE(sync.hasLastSyncServerIp());
  EXPECT_FALSE(sync.isSyncInProgress());
  EXPECT_TRUE(sync.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, 0UL);

  int64_t burstStartUs = fakeTime.monotonicUs();
  sync.runSyncIteration();

  // Last success time = server time at the reply of the best sample, within the burst
  EXPECT_TRUE(sync.hasLastSuccessSync());
  EXPECT_GT(sync.getLastSuccessSyncUs(), burstStartUs + kServerOffsetUs);
  EXPECT_LE(sync.getLastSuccessSyncUs(), fakeTime.monotonicUs() + kServerOffsetUs + 2);
  EXPECT_TRUE(sync.hasLastSyncServerIp());
  EXPECT_EQ(sync.getLastSyncServerIp(), kServerIp);
  EXPECT_FALSE(sync.isSyncInProgress());

  fakeTime.advanceTime(4000);
  EXPECT_TRUE(sync.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, Sync::FAST_SYNC_INTERVAL_MS - 4000UL);
}
