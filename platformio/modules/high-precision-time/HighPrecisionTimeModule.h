#pragma once

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include "HighPrecisionTimeConfig.h"
#include "NtpSyncFilter.h"
#include "log/Logger.h"
#include "preferences/PreferencesStorage.h"
#include "time/SyncClock.h"
#include "time/TimeProvider.h"

// High precision time sync for scheduling events on multiple devices (e.g. synchronized audio start).
//
// A dedicated task runs runSyncIteration() in a loop. It measures the offset between the time of a single NTP
// server and the monotonic clock (TimeProvider::monotonicUs()). The offset never touches the system time, which is
// maintained independently by SystemTimeModule (built-in SNTP).
class HighPrecisionTimeModule : public SyncClock {
public:
  static constexpr uint8_t SAMPLES_PER_SYNC = 5;
  static constexpr size_t NTP_PACKET_SIZE = 48;
  static constexpr uint16_t NTP_PORT = 123;
  static constexpr uint32_t PACKET_TIMEOUT_MS = 400;
  static constexpr uint32_t SAMPLE_GAP_MS = 80;
  static constexpr uint32_t FAST_SYNC_INTERVAL_MS = 10000;
  static constexpr uint32_t SYNC_INTERVAL_MS = 60000;
  static constexpr uint8_t FAST_SYNC_ACCEPT_COUNT = 4;
  static constexpr uint32_t FAILURE_RETRY_MS = 10000;
  static constexpr uint32_t FAILURE_BACKOFF_MS = 60000;
  static constexpr uint8_t MAX_FAST_FAILURE_RETRIES = 6;

  HighPrecisionTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger);
  virtual ~HighPrecisionTimeModule() = default;

  // Starts the sync task if enabled and a server is configured (not in AP mode).
  void setup(bool isAPMode);

  // SyncClock: false until the first accepted sync, or if the sync is not running.
  bool getEpochOffsetUs(int64_t& outOffsetUs) const override;

  bool isRunning() const;
  const char* getServer() const;
  bool hasLastSuccessSync() const;
  int64_t getLastSuccessSyncUs() const;
  bool isSyncInProgress() const;
  bool getNextSyncInMs(unsigned long& outMs) const;
  bool hasLastSyncServerIp() const;
  uint32_t getLastSyncServerIp() const;

  // RTT of the best sample of the last burst (accepted or rejected).
  bool hasLastSyncRtt() const;
  int64_t getLastSyncRttUs() const;
  // Change of the offset at the last accepted sync (clock drift + measurement noise).
  bool hasLastSyncOffset() const;
  int64_t getLastSyncOffsetUs() const;

protected:
  // Starts a task calling runSyncIteration() in a loop, waiting the returned milliseconds between calls.
  virtual void startSyncTask() = 0;
  virtual bool resolveHost(const char* host, uint32_t& outIp) = 0;
  virtual bool openNtpSocket() = 0;
  virtual void closeNtpSocket() = 0;
  // Sends a packet. outT1Us: monotonic time captured immediately before sending.
  virtual bool ntpSend(uint32_t targetIp, const uint8_t* data, size_t len, int64_t& outT1Us) = 0;
  // Waits up to timeoutMs for a packet. Returns its length, 0 on timeout, -1 on error.
  // outT4Us: monotonic time captured immediately after receiving.
  virtual int ntpReceive(uint8_t* buf, size_t maxLen, uint32_t timeoutMs, int64_t& outT4Us) = 0;
  // Protects the state shared between the sync task and other tasks. Only copies happen inside.
  virtual void lockState() const {}
  virtual void unlockState() const {}

  // Runs one sync burst (blocking, called from the sync task). Returns the delay until the next call in ms.
  uint32_t runSyncIteration();

  static int64_t ntpBytesToUnixUs(const uint8_t* buf);

  const NtpSyncFilter& getFilter() const {
    return _filter;
  }

private:
  PreferencesStorage& _preferences;
  TimeProvider& _timeProvider;
  Logger& _logger;
  HighPrecisionTimeConfig _config;
  bool _isRunning = false;

  // Sync task only
  NtpSyncFilter _filter;
  uint8_t _acceptedCount = 0;
  uint8_t _consecutiveFailures = 0;
  uint32_t _requestSeq = 0;

  // Shared state, guarded by lockState() / unlockState()
  bool _hasOffset = false;
  int64_t _offsetUs = 0;
  bool _syncInProgress = false;
  bool _hasNextSync = false;
  int64_t _nextSyncMonoUs = 0;

  bool _hasLastSuccessSync = false;
  int64_t _lastSuccessSyncUs = 0;
  uint32_t _lastSyncServerIp = 0;

  bool _hasLastSyncRtt = false;
  int64_t _lastSyncRttUs = 0;
  bool _hasLastSyncOffset = false;
  int64_t _lastSyncOffsetUs = 0;

  void loadFromPreferences();
  bool runBurst(uint32_t targetIp, NtpSample& outBest);
  bool querySample(uint32_t targetIp, NtpSample& outSample);
  uint32_t onBurstFailed();
  uint32_t onBurstCompleted(uint32_t serverIp, const NtpSample& best);
  void setSyncInProgress(bool inProgress, uint32_t nextDelayMs);
};
