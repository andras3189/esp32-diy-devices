#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <string>

#include "FakeTimeProvider.h"
#include "MockLogger.h"
#include "MockPreferencesStorage.h"
#include "SystemTimeStatusCollector.h"
#include "TestableSystemTimeModule.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnArg;
using ::testing::StrEq;

namespace {

// 2026-01-15 12:00:00 UTC in microseconds (winter -> CET, UTC+1 = 3600s)
constexpr int64_t kWinter2026Us = 1768478400LL * 1000000LL;
// 2026-07-15 12:00:00 UTC in microseconds (summer -> CEST, UTC+2 = 7200s)
constexpr int64_t kSummer2026Us = 1784116800LL * 1000000LL;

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

  NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
};

} // namespace

// ============================================================================
// 1. Setup, Preferences loading, server normalization, and AP mode
// ============================================================================

TEST_F(SystemTimeModuleTest, Setup_WithDefaults_StartsBuiltinNtpWithDefaultServerAndInterval) {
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
}

TEST_F(SystemTimeModuleTest, Setup_WhenServer2EmptyAndServer3Set_PromotesServer3ToSecondSlot) {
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

TEST_F(SystemTimeModuleTest, Setup_InApMode_DoesNotStartBuiltinNtp) {
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(true);
  module.loop(true);

  EXPECT_TRUE(module.getBuiltinNtpCalls().empty());
}

TEST_F(SystemTimeModuleTest, Setup_ZeroSyncIntervalInPreferences_FallsBackToDefault15Minutes) {
  ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(0));

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);

  ASSERT_EQ(module.getBuiltinNtpCalls().size(), 1u);
  EXPECT_EQ(module.getBuiltinNtpCalls()[0].syncIntervalMs, 15U * 60U * 1000U);
}

// ============================================================================
// 2. System time validity
// ============================================================================

TEST_F(SystemTimeModuleTest, MarksTimeValidAfterSystemClockCrossesMinimumThreshold) {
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
// 3. Status and sync info
// ============================================================================

TEST_F(SystemTimeModuleTest, StatusCollectorAndTimezone_ReportsUnixMsAndWinterSummerCetOffsets) {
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

TEST_F(SystemTimeModuleTest, SyncInfo_TracksLastAndNextSyncFromCallbackAndDisablesInApMode) {
  ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(15));

  TestableSystemTimeModule apModule(mockPreferences, fakeTime, mockLogger);
  apModule.setup(true);
  unsigned long nextSyncMs = 0;
  EXPECT_FALSE(apModule.getNextSyncInMs(nextSyncMs));

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);
  EXPECT_FALSE(module.hasLastSuccessSync());
  EXPECT_FALSE(module.getNextSyncInMs(nextSyncMs));

  // Simulate ESP-IDF SNTP sync notification callback
  module.notifyBuiltinSync(kWinter2026Us);
  EXPECT_TRUE(module.hasLastSuccessSync());
  EXPECT_EQ(module.getLastSuccessSyncUs(), kWinter2026Us);

  // 5 minutes later -> 10 minutes remaining until next 15-minute sync
  fakeTime.advanceTime(5UL * 60UL * 1000UL);
  EXPECT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, 10UL * 60UL * 1000UL);
}
