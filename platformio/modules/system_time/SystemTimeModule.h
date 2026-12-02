#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WiFiUdp.h>
#include <limits.h>
#include <stdint.h>

#include "SystemTimeConfig.h"
#include "time/TimeProvider.h"

class SystemTimeModule {
public:
  explicit SystemTimeModule(TimeProvider& timeProvider);

  void setup(bool isAPMode);

  void loop(bool isAPMode);

  bool isTimeValid() const;

  uint64_t now();

  int getTimeZoneOffset() const;

private:
  enum class SyncState : uint8_t {
    IDLE,
    SEND_PACKET,
    WAIT_REPLY
  };

  static constexpr uint8_t MAX_SERVERS = 3;
  static constexpr uint8_t SAMPLES_PER_SYNC = 5;
  static constexpr uint16_t NTP_PORT = 123;
  static constexpr uint16_t NTP_LOCAL_PORT = 2390;
  static constexpr unsigned long BUILTIN_CHECK_INTERVAL_MS = 200;
  static constexpr unsigned long PACKET_TIMEOUT_MS = 400;
  static constexpr unsigned long SAMPLE_GAP_MS = 80;
  static constexpr unsigned long RETRY_INTERVAL_MS = 60000;
  static constexpr int64_t MAX_ACCEPTABLE_JITTER_US = 35000; // 35 ms above min RTT
  static constexpr int64_t MIN_RTT_RELAX_ON_SKIP_US = 10000; // +10 ms relax per skipped sync

  TimeProvider& _timeProvider;
  SystemTimeConfig _config;
  Preferences _preferences;
  WiFiUDP _udp;

  SyncState _state = SyncState::IDLE;
  bool _hasValidTime = false;
  bool _initialSyncPending = true;

  IPAddress _targetIp;
  IPAddress _slotIp[MAX_SERVERS];
  int64_t _minRttPerSlotUs[MAX_SERVERS] = {INT64_MAX, INT64_MAX, INT64_MAX};
  uint8_t _serverSlot = 0;
  uint8_t _sampleIndex = 0;
  uint32_t _requestSeq = 0;
  uint8_t _sentOriginToken[8] = {0};

  unsigned long _lastBuiltinCheckMs = 0;
  unsigned long _stateTimestampMs = 0;
  unsigned long _lastSyncMillis = 0;
  unsigned long _nextSyncIntervalMs = 0;

  int64_t _t1Us = 0;
  int64_t _bestRttUs = INT64_MAX;
  int64_t _bestOffsetUs = 0;

  void loadFromPreferences();
  void setupBuiltinSync();
  void loopBuiltinSync();
  void loopHighPrecisionSync();
  const char* getConfiguredServer(uint8_t slot) const;
  bool tryStartServerSlot(uint8_t startSlot);
  void sendNtpRequest();
  void checkNtpReply();
  void advanceSampleOrFinish();
  void finishServerBurst();
  void abortSync();

  static int64_t getSystemTimeUs();
  static int64_t ntpBytesToUnixUs(const uint8_t* buf);
  static void unixUsToNtpBytes(int64_t unixUs, uint32_t seq, uint8_t* out);
};
