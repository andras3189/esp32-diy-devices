#pragma once

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include "SystemTimeConfig.h"
#include "log/Logger.h"
#include "preferences/PreferencesStorage.h"
#include "time/TimeProvider.h"

class SystemTimeModule {
public:
  static constexpr uint8_t MAX_SERVERS = 3;
  static constexpr uint8_t SAMPLES_PER_SYNC = 5;
  static constexpr size_t NTP_PACKET_SIZE = 48;
  static constexpr uint16_t NTP_PORT = 123;
  static constexpr uint16_t NTP_LOCAL_PORT = 2390;
  static constexpr unsigned long BUILTIN_CHECK_INTERVAL_MS = 200;
  static constexpr unsigned long PACKET_TIMEOUT_MS = 400;
  static constexpr unsigned long SAMPLE_GAP_MS = 80;
  static constexpr unsigned long RETRY_INTERVAL_MS = 60000;
  static constexpr int64_t RTT_OUTLIER_MARGIN_US = 20000;
  static constexpr uint8_t MAX_CONSECUTIVE_RTT_SKIPS = 3;

  SystemTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger);
  virtual ~SystemTimeModule() = default;

  void setup(bool isAPMode);

  void loop(bool isAPMode);

  bool isTimeValid() const;

  uint64_t now();

  int getTimeZoneOffset() const;

  NtpSyncMode getSyncMode() const;
  bool hasLastSuccessSync() const;
  int64_t getLastSuccessSyncUs() const;
  bool isSyncInProgress() const;
  bool getNextSyncInMs(unsigned long& outMs) const;
  bool hasLastSyncServer() const;
  uint32_t getLastSyncServerIp() const;
  const char* getLastSyncServerHost() const;

  bool hasLastSyncRtt() const;
  int64_t getLastSyncRttUs() const;
  bool hasLastSyncOffset() const;
  int64_t getLastSyncOffsetUs() const;

protected:
  enum class SyncState : uint8_t {
    IDLE,
    SEND_PACKET,
    WAIT_REPLY
  };

  virtual void startBuiltinNtp(
      uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) = 0;
  virtual bool isNetworkConnected() const = 0;
  virtual bool resolveHost(const char* host, uint32_t& outIp) = 0;
  virtual bool beginUdp(uint16_t localPort) = 0;
  virtual void stopUdp() = 0;
  virtual bool sendUdpPacket(uint32_t targetIp, uint16_t port, const uint8_t* data, size_t len) = 0;
  virtual int readUdpPacket(uint8_t* buf, size_t maxLen) = 0;

  static int64_t ntpBytesToUnixUs(const uint8_t* buf);
  static void unixUsToNtpBytes(int64_t unixUs, uint32_t seq, uint8_t* out);

  SyncState getSyncState() const {
    return _state;
  }
  uint8_t getCurrentServerSlot() const {
    return _serverSlot;
  }
  uint8_t getSampleIndex() const {
    return _sampleIndex;
  }
  int64_t getBestRttUs() const {
    return _bestRttUs;
  }
  int64_t getBaselineRttUs() const {
    return _baselineRttUs;
  }
  uint8_t getConsecutiveRttSkips() const {
    return _consecutiveRttSkips;
  }

  void notifyBuiltinSync(int64_t syncTimeUs);

private:
  PreferencesStorage& _preferences;
  TimeProvider& _timeProvider;
  Logger& _logger;
  SystemTimeConfig _config;

  SyncState _state = SyncState::IDLE;
  bool _isSyncEnabled = false;
  bool _hasValidTime = false;
  bool _initialSyncPending = true;

  uint32_t _targetIp = 0;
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

  bool _hasBaselineRtt = false;
  int64_t _baselineRttUs = 0;
  uint8_t _consecutiveRttSkips = 0;

  bool _hasLastSuccessSync = false;
  int64_t _lastSuccessSyncUs = 0;
  unsigned long _lastSuccessSyncMillis = 0;
  uint32_t _lastSyncServerIp = 0;
  uint8_t _lastSyncServerSlot = 0;

  bool _hasLastSyncRtt = false;
  int64_t _lastSyncRttUs = 0;
  bool _hasLastSyncOffset = false;
  int64_t _lastSyncOffsetUs = 0;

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
};
