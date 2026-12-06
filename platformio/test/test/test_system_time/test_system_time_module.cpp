#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "FakeTimeProvider.h"
#include "MockLogger.h"
#include "MockPreferencesStorage.h"
#include "SystemTimeStatusCollector.h"
#include "SystemTimeTelemetryCollector.h"
#include "TestableSystemTimeModule.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnArg;
using ::testing::StrEq;

namespace {

using Exchange = TestableSystemTimeModule::Exchange;

constexpr uint32_t kServer1Ip = 0x01020304U;
constexpr uint32_t kServer2Ip = 0x05060708U;
constexpr uint32_t kServer3Ip = 0x090A0B0CU;

// 2026-01-15 12:00:00 UTC in microseconds (winter -> CET, UTC+1 = 3600s)
constexpr int64_t kWinter2026Us = 1768478400LL * 1000000LL;
// 2026-07-15 12:00:00 UTC in microseconds (summer -> CEST, UTC+2 = 7200s)
constexpr int64_t kSummer2026Us = 1784116800LL * 1000000LL;

// Simulated server clock = client monotonic clock + kServerOffsetUs
constexpr int64_t kServerOffsetUs = kWinter2026Us + 123456LL;

// NTP fraction rounding introduces ~1 us error per timestamp
constexpr double kOffsetPrecisionUs = 2.0;

class SystemTimeModuleTest : public ::testing::Test {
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

  void configureMode(NtpSyncMode mode) {
    ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _)).WillByDefault(Return(static_cast<uint8_t>(mode)));
  }

  // High precision module with a reachable server1 replying symmetrically (rtt = 4 ms)
  void setupHighPrecision(TestableSystemTimeModule& module) {
    module.setDnsMapping("pool.ntp.org", kServer1Ip);
    module.setServerOffsetUs(kServerOffsetUs);
    module.setDefaultExchange(Exchange::reply(2000, 2000));
    module.setup(false);
  }

  int64_t getOffsetOrFail(TestableSystemTimeModule& module) {
    int64_t offsetUs = 0;
    EXPECT_TRUE(module.getEpochOffsetUs(offsetUs));
    return offsetUs;
  }

  NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
};

} // namespace

// ============================================================================
// 1. NTP timestamp decoding (including 2036 Era 1 rollover)
// ============================================================================

TEST_F(SystemTimeModuleTest, NtpTimestampCodec_FullServerTimestampDecodesToMicrosecondPrecision) {
  constexpr int64_t kExactUs = kWinter2026Us + 123456LL;
  uint8_t buf[8] = {0};
  TestableSystemTimeModule::encodeFullNtpTimestamp(kExactUs, buf);

  EXPECT_NEAR(static_cast<double>(TestableSystemTimeModule::ntpBytesToUnixUs(buf)), static_cast<double>(kExactUs), 1.0);
}

TEST_F(SystemTimeModuleTest, NtpTimestampCodec_HandlesPost2036Era1RolloverCorrectly) {
  // 2040-06-01 00:00:00 UTC = 2222121600 Unix seconds (past 2036-02-07 NTP 32-bit rollover)
  constexpr int64_t kYear2040Us = 2222121600LL * 1000000LL + 750000LL;
  uint8_t buf[8] = {0};
  TestableSystemTimeModule::encodeFullNtpTimestamp(kYear2040Us, buf);

  // MSB must be 0 after the 2036 rollover
  EXPECT_EQ(buf[0] & 0x80U, 0U);

  int64_t decodedUs = TestableSystemTimeModule::ntpBytesToUnixUs(buf);
  EXPECT_NEAR(static_cast<double>(decodedUs), static_cast<double>(kYear2040Us), 1.0);
}

// ============================================================================
// 2. Setup, Preferences loading, Built-in server normalization, and AP mode
// ============================================================================

TEST_F(SystemTimeModuleTest, Setup_BuiltinModeWithDefaults_StartsBuiltinNtpOnlyWithDefaultServerAndInterval) {
  configureMode(NtpSyncMode::BUILTIN);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);

  EXPECT_CALL(mockPreferences, begin(StrEq("ntp"), true)).WillOnce(Return(true));
  EXPECT_CALL(mockPreferences, end()).Times(1);

  module.setup(false);

  ASSERT_EQ(module.getBuiltinNtpCalls().size(), 1u);
  const auto& call = module.getBuiltinNtpCalls()[0];
  EXPECT_EQ(call.syncIntervalMs, 15U * 60U * 1000U);
  EXPECT_TRUE(call.hasServer1);
  EXPECT_EQ(call.server1, "pool.ntp.org");
  EXPECT_FALSE(call.hasServer2);
  EXPECT_FALSE(call.hasServer3);
  EXPECT_EQ(module.getSyncTaskStartCount(), 0);
}

TEST_F(SystemTimeModuleTest, Setup_BuiltinModeWhenServer2EmptyAndServer3Set_PromotesServer3ToSecondSlot) {
  configureMode(NtpSyncMode::BUILTIN);
  ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(30));
  setPrefString("server1", "ntp1.example.com");
  setPrefString("server3", "ntp3.example.com");

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);

  ASSERT_EQ(module.getBuiltinNtpCalls().size(), 1u);
  const auto& call = module.getBuiltinNtpCalls()[0];
  EXPECT_EQ(call.syncIntervalMs, 30U * 60U * 1000U);
  EXPECT_EQ(call.server1, "ntp1.example.com");
  EXPECT_TRUE(call.hasServer2);
  EXPECT_EQ(call.server2, "ntp3.example.com");
  EXPECT_FALSE(call.hasServer3);
}

TEST_F(SystemTimeModuleTest, Setup_HighPrecisionMode_StartsBuiltinNtpForSystemTimeAndTheSyncTask) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  setPrefString("server1", "192.168.1.10");
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);

  module.setup(false);

  ASSERT_EQ(module.getBuiltinNtpCalls().size(), 1u);
  EXPECT_EQ(module.getBuiltinNtpCalls()[0].server1, "192.168.1.10");
  EXPECT_EQ(module.getSyncTaskStartCount(), 1);
}

TEST_F(SystemTimeModuleTest, Setup_InApMode_StartsNeitherBuiltinNtpNorSyncTask) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule hpModule(mockPreferences, fakeTime, mockLogger);
  hpModule.setup(true);
  hpModule.loop(true);

  EXPECT_TRUE(hpModule.getBuiltinNtpCalls().empty());
  EXPECT_EQ(hpModule.getSyncTaskStartCount(), 0);

  configureMode(NtpSyncMode::BUILTIN);
  TestableSystemTimeModule builtinModule(mockPreferences, fakeTime, mockLogger);
  builtinModule.setup(true);
  builtinModule.loop(true);

  EXPECT_TRUE(builtinModule.getBuiltinNtpCalls().empty());
}

TEST_F(SystemTimeModuleTest, Setup_ZeroSyncIntervalInPreferences_FallsBackToDefault15Minutes) {
  configureMode(NtpSyncMode::BUILTIN);
  ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(0));

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);

  ASSERT_EQ(module.getBuiltinNtpCalls().size(), 1u);
  EXPECT_EQ(module.getBuiltinNtpCalls()[0].syncIntervalMs, 15U * 60U * 1000U);
}

// ============================================================================
// 3. Built-in NTP (system time) validity
// ============================================================================

TEST_F(SystemTimeModuleTest, BuiltinMode_MarksTimeValidAfterSystemClockCrossesMinimumThreshold) {
  configureMode(NtpSyncMode::BUILTIN);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);

  EXPECT_FALSE(module.isTimeValid());

  fakeTime.advanceTime(SystemTimeModule::BUILTIN_CHECK_INTERVAL_MS + 10);
  module.loop(false);
  EXPECT_FALSE(module.isTimeValid());

  // Simulate ESP-IDF SNTP updating the system wall clock in the background
  fakeTime.setCurrentUs(kWinter2026Us);
  fakeTime.advanceTime(SystemTimeModule::BUILTIN_CHECK_INTERVAL_MS + 10);
  module.loop(false);

  EXPECT_TRUE(module.isTimeValid());
}

// ============================================================================
// 4. High precision burst: requests, timing, minimum-RTT sample selection
// ============================================================================

TEST_F(SystemTimeModuleTest, HighPrecision_SendsFiveNtpv4RequestsWithUniqueNoncesAndPicksMinimumRttSample) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);

  // Only the symmetric 2 ms + 2 ms sample gives the true offset; the others are asymmetric
  module.enqueueExchange(Exchange::reply(30000, 2000));
  module.enqueueExchange(Exchange::reply(2000, 40000));
  module.enqueueExchange(Exchange::reply(2000, 2000));
  module.enqueueExchange(Exchange::reply(9000, 3000));
  module.enqueueExchange(Exchange::reply(5000, 5000));

  module.runSyncIteration();

  const auto& sent = module.getSentPackets();
  ASSERT_EQ(sent.size(), SystemTimeModule::SAMPLES_PER_SYNC);
  std::set<std::vector<uint8_t>> nonces;
  for (const auto& packet : sent) {
    ASSERT_EQ(packet.data.size(), SystemTimeModule::NTP_PACKET_SIZE);
    EXPECT_EQ(packet.data[0], 0x23); // LI=0, VN=4, Mode=3
    EXPECT_EQ(packet.targetIp, kServer1Ip);
    nonces.insert(std::vector<uint8_t>(packet.data.begin() + 40, packet.data.end()));
  }
  EXPECT_EQ(nonces.size(), sent.size());

  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
  ASSERT_TRUE(module.hasLastSyncRtt());
  EXPECT_NEAR(static_cast<double>(module.getLastSyncRttUs()), 4000.0, kOffsetPrecisionUs);
  EXPECT_FALSE(module.isSocketOpen());
}

TEST_F(SystemTimeModuleTest, HighPrecision_WaitsSampleGapBetweenRequests) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);

  module.runSyncIteration();

  const auto& sent = module.getSentPackets();
  ASSERT_EQ(sent.size(), SystemTimeModule::SAMPLES_PER_SYNC);
  for (size_t i = 1; i < sent.size(); ++i) {
    EXPECT_GE(sent[i].t1Us - sent[i - 1].t1Us, static_cast<int64_t>(SystemTimeModule::SAMPLE_GAP_MS) * 1000LL);
  }
}

TEST_F(SystemTimeModuleTest, HighPrecision_WhenFourSamplesTimeOutAndOneSucceeds_SyncsFromSingleReply) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);

  module.enqueueExchanges(Exchange::noReply(), 3);
  module.enqueueExchange(Exchange::reply(3000, 3000));
  module.enqueueExchange(Exchange::noReply());

  module.runSyncIteration();

  EXPECT_EQ(module.getSentPackets().size(), SystemTimeModule::SAMPLES_PER_SYNC);
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
  EXPECT_NEAR(static_cast<double>(module.getLastSyncRttUs()), 6000.0, kOffsetPrecisionUs);
}

TEST_F(SystemTimeModuleTest, HighPrecision_OffsetIsIndependentOfSystemTimeChanges) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);
  module.runSyncIteration();
  int64_t offsetUs = getOffsetOrFail(module);

  // Built-in SNTP steps the system clock (e.g. 300 ms off on a noisy device): the high precision offset is unaffected
  fakeTime.setCurrentUs(kServerOffsetUs + fakeTime.monotonicUs() + 300000);
  fakeTime.advanceTime(5000);

  EXPECT_EQ(getOffsetOrFail(module), offsetUs);
  EXPECT_NEAR(static_cast<double>(fakeTime.monotonicUs() + offsetUs),
              static_cast<double>(fakeTime.monotonicUs() + kServerOffsetUs),
              kOffsetPrecisionUs);
}

// ============================================================================
// 5. Packet validation
// ============================================================================

TEST_F(SystemTimeModuleTest, PacketValidation_SkipsShortAndStalePacketsWithinTheSameSample) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);
  module.setDefaultExchange(Exchange::noReply());

  std::vector<uint8_t> unrelatedRequest(SystemTimeModule::NTP_PACKET_SIZE, 0xAB);
  module.enqueueExchange(Exchange::raw(std::vector<uint8_t>(20, 0x24)));
  module.enqueueExchange(Exchange::raw(
      TestableSystemTimeModule::buildServerReply(unrelatedRequest, kServerOffsetUs, kServerOffsetUs + 100)));
  module.enqueueExchange(Exchange::reply(2500, 2500));

  module.runSyncIteration();

  EXPECT_EQ(module.getSentPackets().size(), SystemTimeModule::SAMPLES_PER_SYNC);
  ASSERT_TRUE(module.getFilter().hasModel());
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
  EXPECT_NEAR(static_cast<double>(module.getLastSyncRttUs()), 5000.0, kOffsetPrecisionUs);
}

TEST_F(SystemTimeModuleTest, PacketValidation_RejectsNonServerModeKissOfDeathAndUnsynchronizedReplies) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);
  module.setDefaultExchange(Exchange::noReply());

  Exchange broadcastMode = Exchange::reply(1000, 1000);
  broadcastMode.mode = 5;
  Exchange kissOfDeath = Exchange::reply(1000, 1000);
  kissOfDeath.stratum = 0;
  Exchange unsynchronized = Exchange::reply(1000, 1000);
  unsynchronized.li = 3;
  Exchange invalidStratum = Exchange::reply(1000, 1000);
  invalidStratum.stratum = 16;

  module.enqueueExchange(broadcastMode);
  module.enqueueExchange(kissOfDeath);
  module.enqueueExchange(unsynchronized);
  module.enqueueExchange(invalidStratum);
  module.enqueueExchange(Exchange::reply(4000, 4000)); // the only valid one

  module.runSyncIteration();

  EXPECT_NEAR(static_cast<double>(module.getLastSyncRttUs()), 8000.0, kOffsetPrecisionUs);
}

// ============================================================================
// 6. Server failover and schedule
// ============================================================================

TEST_F(SystemTimeModuleTest, Failover_SkipsUnresolvableAndSilentServersAndSyncsFromNextServer) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  setPrefString("server1", "unresolvable.example.com");
  setPrefString("server2", "silent.example.com");
  setPrefString("server3", "ntp3.example.com");
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("silent.example.com", kServer2Ip);
  module.setDnsMapping("ntp3.example.com", kServer3Ip);
  module.setServerOffsetUs(kServerOffsetUs);
  module.setDefaultExchange(Exchange::reply(2000, 2000));
  module.setup(false);

  module.enqueueExchanges(Exchange::noReply(), SystemTimeModule::SAMPLES_PER_SYNC); // server2 silent

  module.runSyncIteration();

  const auto& sent = module.getSentPackets();
  ASSERT_EQ(sent.size(), 2U * SystemTimeModule::SAMPLES_PER_SYNC);
  EXPECT_EQ(sent.front().targetIp, kServer2Ip);
  EXPECT_EQ(sent.back().targetIp, kServer3Ip);
  EXPECT_EQ(module.getLastSyncServerIp(), kServer3Ip);
  EXPECT_STREQ(module.getLastSyncServerHost(), "ntp3.example.com");
}

TEST_F(SystemTimeModuleTest, Failover_WhenNoServerReplies_RetriesFastThenBacksOff) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setDefaultExchange(Exchange::noReply());
  module.setup(false);

  for (uint8_t i = 0; i < SystemTimeModule::MAX_FAST_FAILURE_RETRIES; ++i) {
    EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::FAILURE_RETRY_MS) << "i=" << int(i);
  }
  EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::FAILURE_BACKOFF_MS);

  int64_t offsetUs = 0;
  EXPECT_FALSE(module.getEpochOffsetUs(offsetUs));
  EXPECT_FALSE(module.hasLastSyncRtt());
}

TEST_F(SystemTimeModuleTest, Failover_WhenSocketCannotBeOpened_ReportsFailure) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);
  module.setOpenSocketResult(false);

  EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::FAILURE_RETRY_MS);
  EXPECT_TRUE(module.getSentPackets().empty());
}

TEST_F(SystemTimeModuleTest, Schedule_UsesFastIntervalForFirstAcceptedSyncsThenNormalInterval) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);

  for (uint8_t i = 1; i < SystemTimeModule::FAST_SYNC_ACCEPT_COUNT; ++i) {
    EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::FAST_SYNC_INTERVAL_MS) << "i=" << int(i);
    fakeTime.advanceTime(SystemTimeModule::FAST_SYNC_INTERVAL_MS);
  }
  EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::SYNC_INTERVAL_MS);
  fakeTime.advanceTime(SystemTimeModule::SYNC_INTERVAL_MS);
  EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::SYNC_INTERVAL_MS);
}

TEST_F(SystemTimeModuleTest, Schedule_RejectedBurstKeepsOffsetAndRetriesWithFastInterval) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);
  for (uint8_t i = 0; i < SystemTimeModule::FAST_SYNC_ACCEPT_COUNT; ++i) {
    module.runSyncIteration();
    fakeTime.advanceTime(SystemTimeModule::FAST_SYNC_INTERVAL_MS);
  }
  int64_t offsetBeforeUs = getOffsetOrFail(module);

  // Noisy period: every sample has a large one-way (downlink) delay -> offset error up to -100 ms
  module.enqueueExchanges(Exchange::reply(2000, 200000), SystemTimeModule::SAMPLES_PER_SYNC);

  EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::FAST_SYNC_INTERVAL_MS);
  EXPECT_EQ(getOffsetOrFail(module), offsetBeforeUs);
  EXPECT_NEAR(static_cast<double>(module.getLastSyncRttUs()), 202000.0, kOffsetPrecisionUs); // reported even if rejected
}

TEST_F(SystemTimeModuleTest, Outage_AfterReconnectHigherRttPathIsAcceptedImmediately) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);
  for (uint8_t i = 0; i < SystemTimeModule::FAST_SYNC_ACCEPT_COUNT; ++i) {
    module.runSyncIteration();
    fakeTime.advanceTime(SystemTimeModule::FAST_SYNC_INTERVAL_MS);
  }

  // Wi-Fi outage: two failed bursts
  module.setDefaultExchange(Exchange::noReply());
  module.runSyncIteration();
  module.runSyncIteration();

  // Reconnected through a farther AP: symmetric 15 ms + 15 ms and the clock drifted 2 ms meanwhile
  module.setServerOffsetUs(kServerOffsetUs + 2000);
  module.setDefaultExchange(Exchange::reply(15000, 15000));
  module.runSyncIteration();

  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs + 2000), kOffsetPrecisionUs);
}

TEST_F(SystemTimeModuleTest, ServerChange_StartsFromScratchWithTheNewServerTime) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  setPrefString("server1", "ntp1.example.com");
  setPrefString("server2", "ntp2.example.com");
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("ntp1.example.com", kServer1Ip);
  module.setDnsMapping("ntp2.example.com", kServer2Ip);
  module.setServerOffsetUs(kServerOffsetUs);
  module.setDefaultExchange(Exchange::reply(2000, 2000));
  module.setup(false);
  module.runSyncIteration();

  // Server1 goes silent, server2's time differs by 80 ms
  module.enqueueExchanges(Exchange::noReply(), SystemTimeModule::SAMPLES_PER_SYNC);
  module.setServerOffsetUs(kServerOffsetUs + 80000);
  EXPECT_EQ(module.runSyncIteration(), SystemTimeModule::FAST_SYNC_INTERVAL_MS);

  EXPECT_EQ(module.getLastSyncServerIp(), kServer2Ip);
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs + 80000), kOffsetPrecisionUs);
}

// ============================================================================
// 7. SyncClock offset source
// ============================================================================

TEST_F(SystemTimeModuleTest, EpochOffset_FallsBackToSystemTimeUntilHighPrecisionSyncIsValid) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);

  int64_t offsetUs = 0;
  EXPECT_FALSE(module.getEpochOffsetUs(offsetUs)); // no time at all

  // Built-in SNTP set the system time 300 ms off
  fakeTime.setCurrentUs(fakeTime.monotonicUs() + kServerOffsetUs + 300000);
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs + 300000), 1.0);

  module.runSyncIteration();
  EXPECT_NEAR(static_cast<double>(getOffsetOrFail(module)), static_cast<double>(kServerOffsetUs), kOffsetPrecisionUs);
}

TEST_F(SystemTimeModuleTest, EpochOffset_BuiltinModeUsesSystemTime) {
  configureMode(NtpSyncMode::BUILTIN);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);

  fakeTime.setCurrentUs(kWinter2026Us);
  EXPECT_EQ(getOffsetOrFail(module), kWinter2026Us - fakeTime.monotonicUs());
}

// ============================================================================
// 8. Status, telemetry and sync info
// ============================================================================

TEST_F(SystemTimeModuleTest, StatusCollectorAndTimezone_ReportsUnixMsAndWinterSummerCetOffsets) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  setPrefString("tz", "CET-1CEST,M3.5.0/2,M10.5.0/3");
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  SystemTimeStatusCollector collector(module);
  module.setup(false);

  // Before valid time -> offset is 0
  EXPECT_EQ(module.getTimeZoneOffset(), 0);

  // Winter timestamp (January -> CET = 3600s)
  fakeTime.setCurrentUs(kWinter2026Us + 456000LL);
  EXPECT_EQ(module.getTimeZoneOffset(), 3600);

  JsonDocument winterDoc;
  collector.getStatus(winterDoc);
  EXPECT_EQ(winterDoc["system"]["unixTimestamp"].as<uint64_t>(), static_cast<uint64_t>((kWinter2026Us + 456000LL) / 1000LL));
  EXPECT_EQ(winterDoc["system"]["timeZoneOffset"].as<int>(), 3600);

  // Summer timestamp (July -> CEST = 7200s)
  fakeTime.setCurrentUs(kSummer2026Us);
  JsonDocument summerDoc;
  collector.getStatus(summerDoc);
  EXPECT_EQ(summerDoc["system"]["timeZoneOffset"].as<int>(), 7200);
}

TEST_F(SystemTimeModuleTest, TelemetryCollector_OmitsRttAndTdBeforeSyncAndInBuiltinMode) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule hpModule(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector hpCollector(hpModule);
  hpModule.setup(false);

  JsonDocument hpDoc;
  hpCollector.getTelemetry(hpDoc);
  std::string hpJson;
  serializeJson(hpDoc, hpJson);
  EXPECT_EQ(hpJson, "null");

  configureMode(NtpSyncMode::BUILTIN);
  TestableSystemTimeModule builtinModule(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector builtinCollector(builtinModule);
  builtinModule.setup(false);
  builtinModule.notifyBuiltinSync(kWinter2026Us);

  JsonDocument builtinDoc;
  builtinCollector.getTelemetry(builtinDoc);
  std::string builtinJson;
  serializeJson(builtinDoc, builtinJson);
  EXPECT_EQ(builtinJson, "null");
}

TEST_F(SystemTimeModuleTest, TelemetryCollector_ReportsRttAfterFirstSyncThenRttAndOffsetChangeWithTwoDecimals) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector collector(module);
  setupHighPrecision(module);

  module.runSyncIteration();
  JsonDocument firstDoc;
  collector.getTelemetry(firstDoc);
  std::string firstJson;
  serializeJson(firstDoc, firstJson);
  EXPECT_EQ(firstJson, "{\"rtt\":4.00}");

  // Clock drifted 1.234 ms until the next sync
  fakeTime.advanceTime(SystemTimeModule::FAST_SYNC_INTERVAL_MS);
  module.setServerOffsetUs(kServerOffsetUs + 1234);
  module.setDefaultExchange(Exchange::reply(2600, 2600));
  module.runSyncIteration();

  JsonDocument secondDoc;
  collector.getTelemetry(secondDoc);
  std::string secondJson;
  serializeJson(secondDoc, secondJson);
  EXPECT_EQ(secondJson, "{\"rtt\":5.20,\"td\":1.23}");
}

TEST_F(SystemTimeModuleTest, SyncInfo_HighPrecisionTracksLastSuccessServerAndNextSyncCountdown) {
  configureMode(NtpSyncMode::HIGH_PRECISION);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  setupHighPrecision(module);

  unsigned long nextSyncMs = 12345;
  EXPECT_FALSE(module.hasLastSuccessSync());
  EXPECT_FALSE(module.hasLastSyncServer());
  EXPECT_FALSE(module.isSyncInProgress());
  EXPECT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, 0UL);

  // Built-in SNTP notifications do not override the high precision sync status
  module.notifyBuiltinSync(kSummer2026Us);
  EXPECT_FALSE(module.hasLastSuccessSync());

  int64_t burstStartUs = fakeTime.monotonicUs();
  module.runSyncIteration();

  // Last success time = server time at the reply of the best sample, within the burst
  EXPECT_TRUE(module.hasLastSuccessSync());
  EXPECT_GT(module.getLastSuccessSyncUs(), burstStartUs + kServerOffsetUs);
  EXPECT_LE(module.getLastSuccessSyncUs(), fakeTime.monotonicUs() + kServerOffsetUs + 2);
  EXPECT_TRUE(module.hasLastSyncServer());
  EXPECT_EQ(module.getLastSyncServerIp(), kServer1Ip);
  EXPECT_STREQ(module.getLastSyncServerHost(), "pool.ntp.org");
  EXPECT_FALSE(module.isSyncInProgress());

  fakeTime.advanceTime(4000);
  EXPECT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, SystemTimeModule::FAST_SYNC_INTERVAL_MS - 4000UL);
}

TEST_F(SystemTimeModuleTest, SyncInfo_BuiltinModeTracksLastAndNextSyncFromCallbackAndDisablesInApMode) {
  configureMode(NtpSyncMode::BUILTIN);
  ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(15));

  TestableSystemTimeModule apModule(mockPreferences, fakeTime, mockLogger);
  apModule.setup(true);
  unsigned long nextSyncMs = 0;
  EXPECT_FALSE(apModule.getNextSyncInMs(nextSyncMs));

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);
  EXPECT_EQ(module.getSyncMode(), NtpSyncMode::BUILTIN);
  EXPECT_FALSE(module.hasLastSuccessSync());
  EXPECT_FALSE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_FALSE(module.isSyncInProgress());

  // Simulate ESP-IDF SNTP sync notification callback
  module.notifyBuiltinSync(kWinter2026Us);
  EXPECT_TRUE(module.hasLastSuccessSync());
  EXPECT_EQ(module.getLastSuccessSyncUs(), kWinter2026Us);
  EXPECT_FALSE(module.hasLastSyncServer());

  // 5 minutes later -> 10 minutes remaining until next 15-minute sync
  fakeTime.advanceTime(5UL * 60UL * 1000UL);
  EXPECT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, 10UL * 60UL * 1000UL);
}
