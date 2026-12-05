#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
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

constexpr uint32_t kServer1Ip = 0x01020304U;
constexpr uint32_t kServer2Ip = 0x05060708U;
constexpr uint32_t kServer3Ip = 0x090A0B0CU;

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

  void configureHighPrecisionPrefs(uint32_t syncIntervalMin = 15) {
    ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
        .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::HIGH_PRECISION)));
    ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(syncIntervalMin));
  }

  // Runs one full 5-sample burst against a simulated server whose true clock is (clientUs + trueOffsetUs).
  // Each sample i has asymmetric one-way delays (upDelayUs[i], downDelayUs[i]) and server processing procUs.
  void runSimulatedBurst(
      TestableSystemTimeModule& module,
      int64_t trueOffsetUs,
      const int64_t upDelayUs[SystemTimeModule::SAMPLES_PER_SYNC],
      const int64_t downDelayUs[SystemTimeModule::SAMPLES_PER_SYNC],
      int64_t serverProcUs = 1000) {
    for (uint8_t i = 0; i < SystemTimeModule::SAMPLES_PER_SYNC; ++i) {
      if (i == 0) {
        // IDLE -> SEND_PACKET, then next loop sends sample 0 immediately
        module.loop(false);
        module.loop(false);
      } else {
        fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
        module.loop(false);
      }

      const auto& sent = module.getSentPackets().back();
      int64_t clientSendUs = fakeTime.getCurrentUs();
      int64_t t2Us = clientSendUs + trueOffsetUs + upDelayUs[i];
      int64_t t3Us = t2Us + serverProcUs;

      fakeTime.advanceTimeUs(upDelayUs[i] + serverProcUs + downDelayUs[i]);
      module.enqueueIncomingPacket(TestableSystemTimeModule::buildServerReply(sent.data, t2Us, t3Us));
      module.loop(false);
    }
  }

  NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
};

} // namespace

// ============================================================================
// 1. NTP timestamp encoding and decoding (including 2036 Era 1 rollover)
// ============================================================================

TEST_F(SystemTimeModuleTest, NtpTimestampCodec_EncodesSeqInLow16BitsAndDecodes2026Timestamp) {
  uint8_t encoded[8] = {0};
  TestableSystemTimeModule::unixUsToNtpBytes(kWinter2026Us + 500000LL, 0xBEEFU, encoded);

  uint16_t low16 = static_cast<uint16_t>((static_cast<uint16_t>(encoded[6]) << 8) | encoded[7]);
  EXPECT_EQ(low16, 0xBEEFU);

  int64_t decodedUs = TestableSystemTimeModule::ntpBytesToUnixUs(encoded);
  // Masking low 16 fraction bits introduces at most ~16 us difference
  EXPECT_NEAR(static_cast<double>(decodedUs), static_cast<double>(kWinter2026Us + 500000LL), 20.0);
}

TEST_F(SystemTimeModuleTest, NtpTimestampCodec_FullServerTimestampRoundTripsToMicrosecondPrecision) {
  constexpr int64_t kExactUs = kWinter2026Us + 123456LL;
  uint8_t buf[8] = {0};
  TestableSystemTimeModule::encodeFullNtpTimestamp(kExactUs, buf);

  EXPECT_NEAR(static_cast<double>(TestableSystemTimeModule::ntpBytesToUnixUs(buf)),
              static_cast<double>(kExactUs),
              1.0);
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

TEST_F(SystemTimeModuleTest, NtpTimestampCodec_NegativeUnixTimeClampsToZeroWithoutCrash) {
  uint8_t buf[8] = {0};
  TestableSystemTimeModule::unixUsToNtpBytes(-5000LL, 0x0001U, buf);

  int64_t decodedUs = TestableSystemTimeModule::ntpBytesToUnixUs(buf);
  EXPECT_GE(decodedUs, 0);
  EXPECT_LT(decodedUs, 100);
}

// ============================================================================
// 2. Setup, Preferences loading, Built-in server normalization, and AP mode
// ============================================================================

TEST_F(SystemTimeModuleTest, Setup_BuiltinModeWithDefaults_StartsBuiltinNtpWithDefaultServerAndInterval) {
  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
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

TEST_F(SystemTimeModuleTest, Setup_BuiltinModeWhenServer2EmptyAndServer3Set_PromotesServer3ToSecondSlot) {
  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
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

TEST_F(SystemTimeModuleTest, SetupAndLoop_InApMode_DoesNotStartBuiltinOrHighPrecisionSync) {
  configureHighPrecisionPrefs();
  TestableSystemTimeModule hpModule(mockPreferences, fakeTime, mockLogger);
  hpModule.setDnsMapping("pool.ntp.org", kServer1Ip);

  hpModule.setup(true);
  hpModule.loop(true);

  EXPECT_TRUE(hpModule.getBuiltinNtpCalls().empty());
  EXPECT_TRUE(hpModule.getSentPackets().empty());
  EXPECT_EQ(hpModule.getBeginUdpCallCount(), 0);
  EXPECT_EQ(hpModule.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);

  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
  TestableSystemTimeModule builtinModule(mockPreferences, fakeTime, mockLogger);
  builtinModule.setup(true);
  builtinModule.loop(true);

  EXPECT_TRUE(builtinModule.getBuiltinNtpCalls().empty());
}

// ============================================================================
// 3. Built-in NTP mode runtime polling
// ============================================================================

TEST_F(SystemTimeModuleTest, BuiltinMode_MarksTimeValidAfterSystemClockCrossesMinimumThreshold) {
  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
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
// 4. High Precision 5-sample burst and minimum-RTT sample selection
// ============================================================================

TEST_F(SystemTimeModuleTest, HighPrecision_SendsFiveNtpv4RequestsWithUniqueOriginTokensAndPicksMinimumRttSample) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  EXPECT_FALSE(module.isTimeValid());

  const int64_t trueOffsetUs = kWinter2026Us - fakeTime.getCurrentUs();
  // Sample 2 has clean symmetric 8ms + 8ms = 16ms RTT; other samples suffer heavy asymmetric Wi-Fi queuing!
  const int64_t upDelayUs[5] = {8000, 8000, 8000, 95000, 8000};
  const int64_t downDelayUs[5] = {72000, 37000, 8000, 25000, 22000};

  runSimulatedBurst(module, trueOffsetUs, upDelayUs, downDelayUs);

  ASSERT_EQ(module.getSentPackets().size(), 5u);
  for (size_t i = 0; i < 5; ++i) {
    const auto& pkt = module.getSentPackets()[i];
    EXPECT_EQ(pkt.targetIp, kServer1Ip);
    EXPECT_EQ(pkt.port, SystemTimeModule::NTP_PORT);
    ASSERT_EQ(pkt.data.size(), SystemTimeModule::NTP_PACKET_SIZE);
    EXPECT_EQ(pkt.data[0], 0x23U); // LI=0, Version=4, Mode=3 (Client)
    if (i > 0) {
      // Originate token at bytes [40..47] must differ across samples
      EXPECT_NE(std::memcmp(&pkt.data[40], &module.getSentPackets()[i - 1].data[40], 8), 0);
    }
  }

  EXPECT_FALSE(module.isUdpOpen());
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);
  EXPECT_TRUE(module.isTimeValid());
  EXPECT_NEAR(static_cast<double>(module.getBestRttUs()), 16000.0, 2.0);

  // Because sample 2 was symmetric (8ms up, 8ms down), the resulting wall clock must match true time within ~2 us
  int64_t expectedWallUs = kWinter2026Us + (fakeTime.millis() - 1000UL) * 1000LL + fakeTime._subMsUs;
  EXPECT_NEAR(static_cast<double>(fakeTime.getCurrentUs()), static_cast<double>(expectedWallUs), 5.0);
}

TEST_F(SystemTimeModuleTest, HighPrecision_RespectsSampleGapBetweenRequests) {
  configureHighPrecisionPrefs();
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Start burst and send sample 0 immediately
  module.loop(false);
  module.loop(false);
  ASSERT_EQ(module.getSentPackets().size(), 1u);

  // Sample 0 reply arrives after 10 ms -> transitions to SEND_PACKET for sample 1
  int64_t t2Us = kWinter2026Us;
  fakeTime.advanceTime(10);
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(module.getSentPackets()[0].data, t2Us, t2Us + 1000));
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::SEND_PACKET);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // Before SAMPLE_GAP_MS (80 ms), loop() must NOT send sample 1 yet
  fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS - 1);
  module.loop(false);
  EXPECT_EQ(module.getSentPackets().size(), 1u);

  // At SAMPLE_GAP_MS, sample 1 is sent
  fakeTime.advanceTime(1);
  module.loop(false);
  EXPECT_EQ(module.getSentPackets().size(), 2u);
}

TEST_F(SystemTimeModuleTest, HighPrecision_WhenFourSamplesTimeoutAndOneSucceeds_SyncsFromSingleValidReply) {
  configureHighPrecisionPrefs();
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  const int64_t trueOffsetUs = kWinter2026Us - fakeTime.getCurrentUs();

  for (uint8_t i = 0; i < SystemTimeModule::SAMPLES_PER_SYNC; ++i) {
    if (i == 0) {
      module.loop(false);
      module.loop(false);
    } else {
      fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
      module.loop(false);
    }

    if (i == 3) {
      const auto& sent = module.getSentPackets().back();
      int64_t t2Us = fakeTime.getCurrentUs() + trueOffsetUs + 10000;
      fakeTime.advanceTimeUs(21000);
      module.enqueueIncomingPacket(TestableSystemTimeModule::buildServerReply(sent.data, t2Us, t2Us + 1000));
      module.loop(false);
    } else {
      fakeTime.advanceTime(SystemTimeModule::PACKET_TIMEOUT_MS);
      module.loop(false);
    }
  }

  EXPECT_TRUE(module.isTimeValid());
  EXPECT_NEAR(static_cast<double>(module.getBestRttUs()), 20000.0, 2.0);
}

TEST_F(SystemTimeModuleTest, HighPrecision_FlushesStaleQueuedUdpPacketsBeforeSendingNewRequest) {
  configureHighPrecisionPrefs();
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Queue garbage packets before sample 0 is sent
  module.enqueueIncomingPacket(std::vector<uint8_t>(48, 0xAA));
  module.enqueueIncomingPacket(std::vector<uint8_t>(12, 0xBB));

  module.loop(false); // IDLE -> SEND_PACKET
  module.loop(false); // Flushes stale packets, sends sample 0 -> WAIT_REPLY

  // Now no packets should remain queued, so loop() stays in WAIT_REPLY until timeout or real reply
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::WAIT_REPLY);
  EXPECT_EQ(module.getSampleIndex(), 0u);
}

// ============================================================================
// 5. Packet validation (short packet, stale token, invalid mode/stratum/t3)
// ============================================================================

TEST_F(SystemTimeModuleTest, PacketValidation_IgnoresShortStaleAndMalformedPacketsAndAcceptsSubsequentValidReply) {
  configureHighPrecisionPrefs();
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Sample 0 times out; keep its request packet so we can forge a delayed stale reply during sample 1!
  module.loop(false);
  module.loop(false);
  std::vector<uint8_t> sample0Req = module.getSentPackets()[0].data;
  fakeTime.advanceTime(SystemTimeModule::PACKET_TIMEOUT_MS);
  module.loop(false);
  ASSERT_EQ(module.getSampleIndex(), 1u);

  // Send sample 1
  fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
  module.loop(false);
  std::vector<uint8_t> sample1Req = module.getSentPackets()[1].data;
  ASSERT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::WAIT_REPLY);

  // 1) Truncated packet (< 48 bytes)
  module.enqueueIncomingPacket(std::vector<uint8_t>(20, 0x24));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // 2) Delayed reply from sample 0 (mismatched originate token)
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample0Req, kWinter2026Us, kWinter2026Us + 1000));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // 3) Invalid NTP mode (mode = 3 client instead of 4 server / 5 broadcast)
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us, kWinter2026Us + 1000, 3, 2));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // 4) Kiss-o'-Death stratum 0 and unsynchronized stratum 16
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us, kWinter2026Us + 1000, 4, 0));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us, kWinter2026Us + 1000, 4, 16));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // 5) Server returning pre-2001 bogus timestamp (t3 < MIN_VALID_UNIX_US)
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, 5000000LL, 5001000LL, 4, 2));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // 6) Unsynchronized leap indicator (LI = 3) and backward server timestamp (t3 < t2)
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us, kWinter2026Us + 1000, 4, 2, 3));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us + 5000, kWinter2026Us + 1000, 4, 2));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 1u);

  // 7) Genuine sample 1 reply arrives before the 400 ms timeout -> accepted!
  fakeTime.advanceTimeUs(15000);
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us, kWinter2026Us + 1000, 4, 2));
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 2u);
}

TEST_F(SystemTimeModuleTest, PacketValidation_DrainsQueuedStalePacketsAndProcessesValidReplyInSingleLoop) {
  configureHighPrecisionPrefs();
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Sample 0 times out
  module.loop(false);
  module.loop(false);
  std::vector<uint8_t> sample0Req = module.getSentPackets()[0].data;
  fakeTime.advanceTime(SystemTimeModule::PACKET_TIMEOUT_MS);
  module.loop(false);
  ASSERT_EQ(module.getSampleIndex(), 1u);

  // Send sample 1
  fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
  module.loop(false);
  std::vector<uint8_t> sample1Req = module.getSentPackets()[1].data;
  ASSERT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::WAIT_REPLY);

  // Queue a truncated packet, a stale sample 0 reply, AND the genuine sample 1 reply together
  fakeTime.advanceTimeUs(12000);
  module.enqueueIncomingPacket(std::vector<uint8_t>(16, 0x24));
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample0Req, kWinter2026Us, kWinter2026Us + 1000));
  module.enqueueIncomingPacket(
      TestableSystemTimeModule::buildServerReply(sample1Req, kWinter2026Us, kWinter2026Us + 1000));

  // A single loop() call must drain the invalid/stale packets and accept sample 1 immediately
  module.loop(false);
  EXPECT_EQ(module.getSampleIndex(), 2u);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::SEND_PACKET);
  EXPECT_NEAR(static_cast<double>(module.getBestRttUs()), 11000.0, 2.0);
}

// ============================================================================
// 6. Server failover, retry intervals, and resetting to primary slot
// ============================================================================

TEST_F(SystemTimeModuleTest, Failover_SkipsUnresolvableAndEmptySlotsAndFallsBackWhenPrimaryServerNeverReplies) {
  configureHighPrecisionPrefs(15);
  setPrefString("server1", "dead.ntp.local");
  setPrefString("server2", ""); // empty optional slot 2
  setPrefString("server3", "backup.ntp.local");

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("dead.ntp.local", kServer1Ip);
  module.setDnsMapping("backup.ntp.local", kServer3Ip);
  module.setup(false);

  // Primary server (slot 0) resolves, but all 5 packets time out
  for (uint8_t i = 0; i < SystemTimeModule::SAMPLES_PER_SYNC; ++i) {
    if (i == 0) {
      module.loop(false);
      module.loop(false);
    } else {
      fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
      module.loop(false);
    }
    fakeTime.advanceTime(SystemTimeModule::PACKET_TIMEOUT_MS);
    module.loop(false);
  }

  // Must automatically skip empty slot 1 and immediately start slot 2 (backup.ntp.local) in SEND_PACKET
  EXPECT_EQ(module.getCurrentServerSlot(), 2u);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::SEND_PACKET);

  // Complete burst on slot 2 with valid replies
  const int64_t trueOffsetUs = kWinter2026Us - fakeTime.getCurrentUs();
  for (uint8_t i = 0; i < SystemTimeModule::SAMPLES_PER_SYNC; ++i) {
    if (i > 0) {
      fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
    }
    module.loop(false);
    const auto& sent = module.getSentPackets().back();
    EXPECT_EQ(sent.targetIp, kServer3Ip);

    int64_t t2Us = fakeTime.getCurrentUs() + trueOffsetUs + 9000;
    fakeTime.advanceTimeUs(19000);
    module.enqueueIncomingPacket(TestableSystemTimeModule::buildServerReply(sent.data, t2Us, t2Us + 1000));
    module.loop(false);
  }

  EXPECT_TRUE(module.isTimeValid());
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);

  // Next sync cycle (60s first-boot refinement) must start from primary slot 0 again, not stick to slot 2!
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  module.loop(false);
  EXPECT_EQ(module.getCurrentServerSlot(), 0u);
}

TEST_F(SystemTimeModuleTest, SyncSchedule_Uses60sRefinementAfterFirstSyncThenConfiguredIntervalAfterwards) {
  configureHighPrecisionPrefs(15); // 15 min = 900,000 ms
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  const int64_t delaysUs[5] = {5000, 5000, 5000, 5000, 5000};
  const int64_t initialOffsetUs = kWinter2026Us - fakeTime.getCurrentUs();

  // 1st sync (boot)
  runSimulatedBurst(module, initialOffsetUs, delaysUs, delaysUs);
  ASSERT_TRUE(module.isTimeValid());
  module.clearSentPackets();

  // Before 60s -> stays IDLE
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS - 1);
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);

  // At 60s -> 2nd sync (first-boot refinement) triggers
  fakeTime.advanceTime(1);
  runSimulatedBurst(module, 0, delaysUs, delaysUs);
  ASSERT_EQ(module.getSentPackets().size(), 5u);
  module.clearSentPackets();

  // After 2nd sync, 60s is NOT enough anymore — must wait full 15 minutes (900,000 ms)!
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS + 1000);
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);

  fakeTime.advanceTime(15UL * 60UL * 1000UL - (SystemTimeModule::RETRY_INTERVAL_MS + 1000));
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::SEND_PACKET);
}

TEST_F(SystemTimeModuleTest, Failover_WhenAllDnsLookupsFail_RetriesAfter60Seconds) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  // No DNS mapping registered -> DNS fails
  module.setup(false);

  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);
  EXPECT_FALSE(module.isTimeValid());

  // Register DNS and verify retry happens at 60s
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS - 1);
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);

  fakeTime.advanceTime(1);
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::SEND_PACKET);
}

TEST_F(SystemTimeModuleTest, DnsResolution_ReResolvesHostOnEachSyncCycleAndFollowsPoolRotation) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  const int64_t fastHalfRtt[5] = {5000, 5000, 5000, 5000, 5000};
  runSimulatedBurst(module, kWinter2026Us - fakeTime.getCurrentUs(), fastHalfRtt, fastHalfRtt);
  EXPECT_EQ(module.getResolveCallCount(), 1);

  // DNS pool rotates to another server within normal RTT range (30ms RTT <= 2*10ms + 20ms)
  module.setDnsMapping("pool.ntp.org", kServer2Ip);
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  module.clearSentPackets();
  const int64_t nextHalfRtt[5] = {15000, 15000, 15000, 15000, 15000};
  int64_t offsetBefore = fakeTime._wallOffsetUs;
  runSimulatedBurst(module, 3000, nextHalfRtt, nextHalfRtt);

  EXPECT_EQ(module.getResolveCallCount(), 2);
  ASSERT_EQ(module.getSentPackets().size(), 5u);
  for (const auto& sent : module.getSentPackets()) {
    EXPECT_EQ(sent.targetIp, kServer2Ip);
  }
  EXPECT_NEAR(static_cast<double>(module.getBestRttUs()), 30000.0, 2.0);
  EXPECT_NEAR(static_cast<double>(fakeTime._wallOffsetUs - offsetBefore), 3000.0, 5.0);
}

TEST_F(SystemTimeModuleTest, OutlierFilter_SkipsTransientHighRttSpikeAndRetriesIn60Seconds) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // 1st sync (cold boot): 10 ms RTT -> establishes baseline = 10 ms
  const int64_t cleanHalfRtt[5] = {5000, 5000, 5000, 5000, 5000};
  runSimulatedBurst(module, kWinter2026Us - fakeTime.getCurrentUs(), cleanHalfRtt, cleanHalfRtt);
  ASSERT_TRUE(module.isTimeValid());
  EXPECT_NEAR(static_cast<double>(module.getBaselineRttUs()), 10000.0, 2.0);
  EXPECT_EQ(module.getConsecutiveRttSkips(), 0u);

  // 2nd sync (60s refinement): 10 ms RTT, offset = -2 ms -> updates telemetry rtt & td
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  runSimulatedBurst(module, -2000, cleanHalfRtt, cleanHalfRtt);
  ASSERT_TRUE(module.hasLastSyncRtt());
  ASSERT_TRUE(module.hasLastSyncOffset());
  int64_t lastRttBefore = module.getLastSyncRttUs();
  int64_t lastOffsetBefore = module.getLastSyncOffsetUs();
  int64_t wallOffsetBefore = fakeTime._wallOffsetUs;

  // 3rd sync (15 min later): asymmetric 100 ms RTT spike (10ms up, 90ms down -> ~40ms bogus offset)
  // Threshold is 2 * 10ms + 20ms = 40ms -> must be skipped without touching the clock!
  fakeTime.advanceTime(15UL * 60UL * 1000UL);
  const int64_t spikeUp[5] = {10000, 10000, 10000, 10000, 10000};
  const int64_t spikeDown[5] = {90000, 90000, 90000, 90000, 90000};
  runSimulatedBurst(module, 0, spikeUp, spikeDown);

  EXPECT_EQ(module.getConsecutiveRttSkips(), 1u);
  EXPECT_EQ(fakeTime._wallOffsetUs, wallOffsetBefore);
  EXPECT_EQ(module.getLastSyncRttUs(), lastRttBefore);
  EXPECT_EQ(module.getLastSyncOffsetUs(), lastOffsetBefore);

  // Next sync must be scheduled in 60s (RETRY_INTERVAL_MS), not 15 minutes
  unsigned long nextSyncMs = 0;
  ASSERT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, SystemTimeModule::RETRY_INTERVAL_MS);

  // 60s later: clean 10 ms RTT with real +4 ms drift -> accepted, skips reset to 0
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  runSimulatedBurst(module, 4000, cleanHalfRtt, cleanHalfRtt);

  EXPECT_EQ(module.getConsecutiveRttSkips(), 0u);
  EXPECT_NEAR(static_cast<double>(fakeTime._wallOffsetUs - wallOffsetBefore), 4000.0, 5.0);
  EXPECT_NEAR(static_cast<double>(module.getLastSyncOffsetUs()), 4000.0, 5.0);
}

TEST_F(SystemTimeModuleTest, OutlierFilter_AdaptsToPermanentlyHigherRttAfterMaxConsecutiveSkips) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Initial sync with 10 ms RTT
  const int64_t fastHalfRtt[5] = {5000, 5000, 5000, 5000, 5000};
  runSimulatedBurst(module, kWinter2026Us - fakeTime.getCurrentUs(), fastHalfRtt, fastHalfRtt);
  ASSERT_TRUE(module.isTimeValid());

  // Network permanently moves to 120 ms RTT (> 2 * 10ms + 20ms = 40ms)
  const int64_t slowHalfRtt[5] = {60000, 60000, 60000, 60000, 60000};
  int64_t wallOffsetBefore = fakeTime._wallOffsetUs;

  for (uint8_t skip = 1; skip <= SystemTimeModule::MAX_CONSECUTIVE_RTT_SKIPS; ++skip) {
    fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
    runSimulatedBurst(module, 5000, slowHalfRtt, slowHalfRtt);
    EXPECT_EQ(module.getConsecutiveRttSkips(), skip);
    EXPECT_EQ(fakeTime._wallOffsetUs, wallOffsetBefore);
  }

  // On the attempt after MAX_CONSECUTIVE_RTT_SKIPS, it must accept and adapt the baseline
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  runSimulatedBurst(module, 5000, slowHalfRtt, slowHalfRtt);

  EXPECT_EQ(module.getConsecutiveRttSkips(), 0u);
  EXPECT_NEAR(static_cast<double>(fakeTime._wallOffsetUs - wallOffsetBefore), 5000.0, 5.0);
  EXPECT_NEAR(static_cast<double>(module.getBaselineRttUs()), 120000.0, 2.0);
}

TEST_F(SystemTimeModuleTest, OutlierFilter_ColdBootAcceptsHighRttAndRefinementQuicklyLowersBaseline) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Cold boot happens during a noisy 100 ms RTT burst -> must still accept to leave 1970
  const int64_t noisyHalfRtt[5] = {50000, 50000, 50000, 50000, 50000};
  runSimulatedBurst(module, kWinter2026Us - fakeTime.getCurrentUs(), noisyHalfRtt, noisyHalfRtt);
  ASSERT_TRUE(module.isTimeValid());
  EXPECT_NEAR(static_cast<double>(module.getBaselineRttUs()), 100000.0, 2.0);

  // 60s refinement has clean 10 ms RTT -> baseline drops quickly to (100 + 3*10)/4 = 32.5 ms
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  const int64_t cleanHalfRtt[5] = {5000, 5000, 5000, 5000, 5000};
  runSimulatedBurst(module, 0, cleanHalfRtt, cleanHalfRtt);
  EXPECT_NEAR(static_cast<double>(module.getBaselineRttUs()), 32500.0, 5.0);

  // Next 15-min sync with a 100 ms spike (> 2*32.5 + 20 = 85 ms) is now caught and skipped!
  fakeTime.advanceTime(15UL * 60UL * 1000UL);
  int64_t wallOffsetBefore = fakeTime._wallOffsetUs;
  runSimulatedBurst(module, 25000, noisyHalfRtt, noisyHalfRtt);
  EXPECT_EQ(module.getConsecutiveRttSkips(), 1u);
  EXPECT_EQ(fakeTime._wallOffsetUs, wallOffsetBefore);
}

// ============================================================================
// 7. Mid-burst Wi-Fi disconnect and SystemTimeStatusCollector / TimeZone offset
// ============================================================================

TEST_F(SystemTimeModuleTest, NetworkDisconnect_MidBurstAbortsUdpAndImmediatelyResumesWhenReconnectedBeforeFirstSync) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  module.loop(false);
  module.loop(false);
  ASSERT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::WAIT_REPLY);
  ASSERT_TRUE(module.isUdpOpen());

  // Wi-Fi drops mid-burst
  module.setNetworkConnected(false);
  module.loop(false);

  EXPECT_FALSE(module.isUdpOpen());
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::IDLE);
  EXPECT_FALSE(module.isTimeValid());

  // Wi-Fi reconnects 5 seconds later -> must start syncing immediately without waiting 15 minutes
  fakeTime.advanceTime(5000);
  module.setNetworkConnected(true);
  module.loop(false);
  EXPECT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::SEND_PACKET);
}

TEST_F(SystemTimeModuleTest, StatusCollectorAndTimezone_ReportsUnixMsAndWinterSummerCetOffsets) {
  configureHighPrecisionPrefs(15);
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
  EXPECT_EQ(winterDoc["system"]["unixTimestamp"].as<uint64_t>(),
            static_cast<uint64_t>((kWinter2026Us + 456000LL) / 1000LL));
  EXPECT_EQ(winterDoc["system"]["timeZoneOffset"].as<int>(), 3600);

  // Summer timestamp (July -> CEST = 7200s)
  fakeTime.setCurrentUs(kSummer2026Us);
  JsonDocument summerDoc;
  collector.getStatus(summerDoc);
  EXPECT_EQ(summerDoc["system"]["timeZoneOffset"].as<int>(), 7200);
}

TEST_F(SystemTimeModuleTest, TelemetryCollector_OmitsRttAndTdBeforeSyncAndInBuiltinMode) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule hpModule(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector hpCollector(hpModule);
  hpModule.setup(false);

  JsonDocument hpDoc;
  hpCollector.getTelemetry(hpDoc);
  std::string hpJson;
  serializeJson(hpDoc, hpJson);
  EXPECT_EQ(hpJson, "null");
  EXPECT_FALSE(hpModule.hasLastSyncRtt());
  EXPECT_FALSE(hpModule.hasLastSyncOffset());

  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
  TestableSystemTimeModule builtinModule(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector builtinCollector(builtinModule);
  builtinModule.setup(false);
  fakeTime.setCurrentUs(kWinter2026Us);
  fakeTime.advanceTime(SystemTimeModule::BUILTIN_CHECK_INTERVAL_MS + 10);
  builtinModule.loop(false);
  ASSERT_TRUE(builtinModule.isTimeValid());

  JsonDocument builtinDoc;
  builtinCollector.getTelemetry(builtinDoc);
  std::string builtinJson;
  serializeJson(builtinDoc, builtinJson);
  EXPECT_EQ(builtinJson, "null");
}

TEST_F(SystemTimeModuleTest, TelemetryCollector_ColdBootReportsRttFirstThenRttAndTdWithTwoDecimals) {
  configureHighPrecisionPrefs(15);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector collector(module);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Sync 1 from cold boot (clock at 1970): RTT = 16.50 ms, offset is ~56 years -> report rtt, omit td
  const int64_t sync1HalfRtt[5] = {8250, 8250, 8250, 8250, 8250};
  runSimulatedBurst(module, kWinter2026Us - fakeTime.getCurrentUs(), sync1HalfRtt, sync1HalfRtt);

  JsonDocument doc1;
  collector.getTelemetry(doc1);
  std::string json1;
  serializeJson(doc1, json1);
  EXPECT_EQ(json1, "{\"rtt\":16.50}");
  EXPECT_TRUE(module.hasLastSyncRtt());
  EXPECT_FALSE(module.hasLastSyncOffset());

  // Sync 2 (60s refinement, clock already valid): RTT = 21.50 ms, offset = -23.05 ms -> both reported
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  const int64_t sync2HalfRtt[5] = {10750, 10750, 10750, 10750, 10750};
  runSimulatedBurst(module, -23050, sync2HalfRtt, sync2HalfRtt);

  JsonDocument doc2;
  collector.getTelemetry(doc2);
  std::string json2;
  serializeJson(doc2, json2);
  EXPECT_EQ(json2, "{\"rtt\":21.50,\"td\":-23.05}");

  // Mid-burst (next sync started, no reply yet): telemetry keeps the last completed sync values
  fakeTime.advanceTime(15UL * 60UL * 1000UL);
  module.loop(false);
  module.loop(false);
  ASSERT_EQ(module.getSyncState(), TestableSystemTimeModule::SyncState::WAIT_REPLY);

  JsonDocument docMidBurst;
  collector.getTelemetry(docMidBurst);
  std::string jsonMidBurst;
  serializeJson(docMidBurst, jsonMidBurst);
  EXPECT_EQ(jsonMidBurst, "{\"rtt\":21.50,\"td\":-23.05}");
}

TEST_F(SystemTimeModuleTest, TelemetryCollector_WarmRebootReportsBothRttAndTdImmediatelyAndNormalizesNegativeZero) {
  configureHighPrecisionPrefs(15);
  fakeTime.setCurrentUs(kWinter2026Us);
  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  SystemTimeTelemetryCollector collector(module);
  module.setDnsMapping("pool.ntp.org", kServer1Ip);
  module.setup(false);

  // Sync 1 on warm reboot (clock already valid): RTT = 18.64 ms, offset = -6.89 ms
  const int64_t sync1HalfRtt[5] = {9320, 9320, 9320, 9320, 9320};
  runSimulatedBurst(module, -6890, sync1HalfRtt, sync1HalfRtt);

  JsonDocument doc1;
  collector.getTelemetry(doc1);
  std::string json1;
  serializeJson(doc1, json1);
  EXPECT_EQ(json1, "{\"rtt\":18.64,\"td\":-6.89}");

  // Sync 2 with tiny negative offset (-2 us = -0.002 ms): must format as 0.00, not -0.00
  fakeTime.advanceTime(SystemTimeModule::RETRY_INTERVAL_MS);
  const int64_t sync2HalfRtt[5] = {5000, 5000, 5000, 5000, 5000};
  runSimulatedBurst(module, -2, sync2HalfRtt, sync2HalfRtt);

  JsonDocument doc2;
  collector.getTelemetry(doc2);
  std::string json2;
  serializeJson(doc2, json2);
  EXPECT_EQ(json2, "{\"rtt\":10.00,\"td\":0.00}");
}

TEST_F(SystemTimeModuleTest, SyncInfo_HighPrecisionTracksLastSuccessServerAndNextSyncCountdown) {
  configureHighPrecisionPrefs(15);
  setPrefString("server1", "dead.ntp.local");
  setPrefString("server2", "backup.ntp.local");

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setDnsMapping("backup.ntp.local", kServer2Ip);
  module.setup(false);

  EXPECT_EQ(module.getSyncMode(), NtpSyncMode::HIGH_PRECISION);
  EXPECT_FALSE(module.hasLastSuccessSync());
  EXPECT_FALSE(module.hasLastSyncServer());
  EXPECT_FALSE(module.isSyncInProgress());

  // Before initial sync, next sync countdown is 0 ms
  unsigned long nextSyncMs = 12345;
  EXPECT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, 0UL);

  // Start burst -> sync in progress, getNextSyncInMs returns false
  module.loop(false);
  module.loop(false);
  EXPECT_TRUE(module.isSyncInProgress());
  EXPECT_FALSE(module.getNextSyncInMs(nextSyncMs));

  // Complete remaining 4 samples on fallback slot 1 (backup.ntp.local)
  const int64_t trueOffsetUs = kWinter2026Us - fakeTime.getCurrentUs();
  for (uint8_t i = 0; i < SystemTimeModule::SAMPLES_PER_SYNC; ++i) {
    if (i > 0) {
      fakeTime.advanceTime(SystemTimeModule::SAMPLE_GAP_MS);
      module.loop(false);
    }
    const auto& sent = module.getSentPackets().back();
    int64_t t2Us = fakeTime.getCurrentUs() + trueOffsetUs + 5000;
    fakeTime.advanceTimeUs(11000);
    module.enqueueIncomingPacket(TestableSystemTimeModule::buildServerReply(sent.data, t2Us, t2Us + 1000));
    module.loop(false);
  }

  EXPECT_FALSE(module.isSyncInProgress());
  EXPECT_TRUE(module.hasLastSuccessSync());
  EXPECT_NEAR(static_cast<double>(module.getLastSuccessSyncUs()), static_cast<double>(fakeTime.getCurrentUs()), 5.0);
  EXPECT_TRUE(module.hasLastSyncServer());
  EXPECT_EQ(module.getLastSyncServerIp(), kServer2Ip);
  ASSERT_NE(module.getLastSyncServerHost(), nullptr);
  EXPECT_STREQ(module.getLastSyncServerHost(), "backup.ntp.local");

  // 20s after first sync (60s refinement interval) -> 40s remaining
  fakeTime.advanceTime(20000);
  EXPECT_TRUE(module.getNextSyncInMs(nextSyncMs));
  EXPECT_EQ(nextSyncMs, 40000UL);
}

TEST_F(SystemTimeModuleTest, SyncInfo_BuiltinModeTracksLastAndNextSyncFromCallbackAndDisablesInApMode) {
  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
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

TEST_F(SystemTimeModuleTest, Setup_ZeroSyncIntervalInPreferences_FallsBackToDefault15Minutes) {
  ON_CALL(mockPreferences, getUChar(StrEq("syncMode"), _))
      .WillByDefault(Return(static_cast<uint8_t>(NtpSyncMode::BUILTIN)));
  ON_CALL(mockPreferences, getUInt(StrEq("syncInt"), _)).WillByDefault(Return(0));

  TestableSystemTimeModule module(mockPreferences, fakeTime, mockLogger);
  module.setup(false);

  ASSERT_EQ(module.getBuiltinNtpCalls().size(), 1u);
  EXPECT_EQ(module.getBuiltinNtpCalls()[0].syncIntervalMs, 15U * 60U * 1000U);
}
