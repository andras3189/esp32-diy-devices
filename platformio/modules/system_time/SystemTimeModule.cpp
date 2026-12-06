#include "SystemTimeModule.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static constexpr time_t MIN_VALID_UNIX_TIMESTAMP = 1000000000L;
static constexpr int64_t MIN_VALID_UNIX_US = static_cast<int64_t>(MIN_VALID_UNIX_TIMESTAMP) * 1000000LL;
static constexpr uint64_t NTP_UNIX_EPOCH_DIFF = 2208988800ULL;

namespace {

const char* decisionName(NtpFilterDecision decision) {
  switch (decision) {
  case NtpFilterDecision::ACCEPTED_INITIAL:
    return "accepted (initial)";
  case NtpFilterDecision::ACCEPTED:
    return "accepted";
  case NtpFilterDecision::ACCEPTED_STEP:
    return "accepted (step)";
  case NtpFilterDecision::REJECTED_RTT:
    return "rejected (rtt)";
  case NtpFilterDecision::REJECTED_OFFSET:
    return "rejected (offset)";
  default:
    return "?";
  }
}

bool isAccepted(NtpFilterDecision decision) {
  return decision == NtpFilterDecision::ACCEPTED_INITIAL || decision == NtpFilterDecision::ACCEPTED ||
         decision == NtpFilterDecision::ACCEPTED_STEP;
}

void writeUint32Be(uint8_t* out, uint32_t value) {
  out[0] = static_cast<uint8_t>((value >> 24) & 0xFF);
  out[1] = static_cast<uint8_t>((value >> 16) & 0xFF);
  out[2] = static_cast<uint8_t>((value >> 8) & 0xFF);
  out[3] = static_cast<uint8_t>(value & 0xFF);
}

} // namespace

SystemTimeModule::SystemTimeModule(
    PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
    : _preferences(preferences), _timeProvider(timeProvider), _logger(logger) {}

void SystemTimeModule::setup(bool isAPMode) {
  loadFromPreferences();
  _isSyncEnabled = !isAPMode;

  setenv("TZ", _config.timeZone, 1);
  tzset();

  if (isAPMode) {
    return;
  }

  setupBuiltinSync();

  if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
    _logger.printf("NTP High Precision sync enabled, servers: [1]=%s, [2]=%s, [3]=%s\n",
                   _config.ntpServer1,
                   _config.ntpServer2[0] != '\0' ? _config.ntpServer2 : "(none)",
                   _config.ntpServer3[0] != '\0' ? _config.ntpServer3 : "(none)");
    startSyncTask();
  }
}

void SystemTimeModule::setupBuiltinSync() {
  uint32_t syncIntervalMs = static_cast<uint32_t>(_config.syncIntervalMin * 60UL * 1000UL);

  const char* s2 = _config.ntpServer2[0] != '\0' ? _config.ntpServer2 : nullptr;
  const char* s3 = _config.ntpServer3[0] != '\0' ? _config.ntpServer3 : nullptr;
  if (s2 == nullptr && s3 != nullptr) {
    s2 = s3;
    s3 = nullptr;
  }

  _logger.printf("NTP built-in sync, interval=%u min, servers: [1]=%s, [2]=%s, [3]=%s\n",
                 static_cast<unsigned int>(_config.syncIntervalMin),
                 _config.ntpServer1,
                 s2 != nullptr ? s2 : "(none)",
                 s3 != nullptr ? s3 : "(none)");
  startBuiltinNtp(syncIntervalMs, _config.ntpServer1, s2, s3);
}

void SystemTimeModule::loop(bool isAPMode) {
  if (isAPMode) {
    return;
  }
  loopBuiltinSync();
}

void SystemTimeModule::loopBuiltinSync() {
  if (_hasValidTime) {
    return;
  }

  unsigned long nowMs = _timeProvider.millis();
  if (nowMs - _lastBuiltinCheckMs > BUILTIN_CHECK_INTERVAL_MS) {
    int64_t nowUs = _timeProvider.getCurrentUs();
    if (nowUs >= MIN_VALID_UNIX_US) {
      _logger.println("Time set from built-in NTP");
      time_t nowSec = static_cast<time_t>(nowUs / 1000000LL);
      struct tm timeinfo;
      localtime_r(&nowSec, &timeinfo);
      _logger.printf("Current time: %s", asctime(&timeinfo));
      _hasValidTime = true;
    }
    _lastBuiltinCheckMs = nowMs;
  }
}

// ---------------------------------------------------------------------------
// High precision sync (runs in the sync task)
// ---------------------------------------------------------------------------

uint32_t SystemTimeModule::runSyncIteration() {
  setSyncInProgress(true, 0);

  for (uint8_t slot = 0; slot < MAX_SERVERS; ++slot) {
    const char* host = getConfiguredServer(slot);
    if (host == nullptr || host[0] == '\0') {
      continue;
    }

    uint32_t serverIp = 0;
    if (!resolveHost(host, serverIp) || serverIp == 0) {
      _logger.printf("NTP DNS resolve failed for [%u] %s\n", static_cast<unsigned int>(slot + 1), host);
      continue;
    }

    if (!openNtpSocket()) {
      _logger.println("NTP socket open failed");
      continue;
    }
    NtpSample best;
    bool hasSample = runBurst(serverIp, best);
    closeNtpSocket();

    if (hasSample) {
      uint32_t nextDelayMs = onBurstCompleted(slot, serverIp, best);
      setSyncInProgress(false, nextDelayMs);
      return nextDelayMs;
    }
    _logger.printf("NTP no reply from [%u] %s\n", static_cast<unsigned int>(slot + 1), host);
  }

  uint32_t nextDelayMs = onBurstFailed();
  setSyncInProgress(false, nextDelayMs);
  return nextDelayMs;
}

bool SystemTimeModule::runBurst(uint32_t targetIp, NtpSample& outBest) {
  outBest.rttUs = INT64_MAX;
  for (uint8_t i = 0; i < SAMPLES_PER_SYNC; ++i) {
    if (i > 0) {
      _timeProvider.delay(SAMPLE_GAP_MS);
    }
    NtpSample sample;
    if (querySample(targetIp, sample) && sample.rttUs < outBest.rttUs) {
      outBest = sample;
    }
  }
  return outBest.rttUs != INT64_MAX;
}

bool SystemTimeModule::querySample(uint32_t targetIp, NtpSample& outSample) {
  uint8_t request[NTP_PACKET_SIZE];
  memset(request, 0, sizeof(request));
  request[0] = 0x23; // LI=0, Version=4, Mode=3 (Client)

  // Transmit timestamp is only used as a nonce: the server echoes it back in the origin timestamp field
  uint8_t* nonce = &request[40];
  writeUint32Be(nonce, ++_requestSeq);
  writeUint32Be(nonce + 4, static_cast<uint32_t>(_timeProvider.monotonicUs()));

  int64_t t1Us = 0;
  if (!ntpSend(targetIp, request, sizeof(request), t1Us)) {
    return false;
  }

  const int64_t deadlineUs = t1Us + static_cast<int64_t>(PACKET_TIMEOUT_MS) * 1000LL;
  uint8_t reply[NTP_PACKET_SIZE];
  while (true) {
    int64_t remainingUs = deadlineUs - _timeProvider.monotonicUs();
    if (remainingUs <= 0) {
      return false;
    }

    int64_t t4Us = 0;
    int len = ntpReceive(reply, sizeof(reply), static_cast<uint32_t>((remainingUs + 999) / 1000), t4Us);
    if (len <= 0) {
      return false; // timeout or socket error
    }
    if (len < static_cast<int>(sizeof(reply)) || memcmp(&reply[24], nonce, 8) != 0) {
      continue; // short packet or late reply to an earlier request
    }

    uint8_t li = (reply[0] >> 6) & 0x03;
    uint8_t mode = reply[0] & 0x07;
    uint8_t stratum = reply[1];
    if (li == 3 || mode != 4 || stratum == 0 || stratum >= 16) {
      return false; // unsynchronized server or Kiss-o'-Death
    }

    int64_t t2Us = ntpBytesToUnixUs(&reply[32]);
    int64_t t3Us = ntpBytesToUnixUs(&reply[40]);
    if (t2Us < MIN_VALID_UNIX_US || t3Us < t2Us) {
      return false;
    }

    int64_t rttUs = (t4Us - t1Us) - (t3Us - t2Us);
    if (rttUs < 0) {
      return false;
    }

    outSample.localUs = t4Us;
    outSample.rttUs = rttUs;
    outSample.offsetUs = ((t2Us - t1Us) + (t3Us - t4Us)) / 2;
    return true;
  }
}

uint32_t SystemTimeModule::onBurstCompleted(uint8_t slot, uint32_t serverIp, const NtpSample& best) {
  if (slot != _filterServerSlot) {
    // A different server is a different time reference: start from scratch
    if (_filterServerSlot != UINT8_MAX) {
      _logger.printf("NTP server changed to [%u]\n", static_cast<unsigned int>(slot + 1));
    }
    _filter.reset();
    _filterServerSlot = slot;
    _acceptedCount = 0;
  }
  _consecutiveFailures = 0;

  bool hadModel = _filter.hasModel();
  int64_t previousOffsetUs = _filter.getOffsetUs();
  NtpFilterDecision decision = _filter.addSample(best);
  bool accepted = isAccepted(decision);
  int64_t offsetUs = _filter.getOffsetUs();
  int64_t syncTimeUs = best.localUs + offsetUs;
  unsigned long nowMillis = _timeProvider.millis();

  lockState();
  _hasLastSyncRtt = true;
  _lastSyncRttUs = best.rttUs;
  if (accepted) {
    _hpValid = true;
    _hpOffsetUs = offsetUs;
    _hasLastSuccessSync = true;
    _lastSuccessSyncUs = syncTimeUs;
    _lastSuccessSyncMillis = nowMillis;
    _lastSyncServerIp = serverIp;
    _lastSyncServerSlot = slot;
    if (hadModel) {
      _hasLastSyncOffset = true;
      _lastSyncOffsetUs = offsetUs - previousOffsetUs;
    }
  }
  unlockState();

  double offsetDiffMs = hadModel ? (best.offsetUs - previousOffsetUs) / 1000.0 : 0.0;
  _logger.printf("NTP [%u] %s: rtt=%.2f ms (min %.2f ms), offset diff=%.2f ms\n",
                 static_cast<unsigned int>(slot + 1),
                 decisionName(decision),
                 best.rttUs / 1000.0,
                 _filter.getMinRttUs() / 1000.0,
                 offsetDiffMs);

  if (decision == NtpFilterDecision::ACCEPTED_INITIAL) {
    time_t currentSec = static_cast<time_t>(syncTimeUs / 1000000LL);
    struct tm timeinfo;
    gmtime_r(&currentSec, &timeinfo);
    // strftime into a local buffer: asctime() uses a static buffer shared with other tasks
    char timeBuf[32];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &timeinfo);
    _logger.printf("NTP High Precision time (UTC): %s\n", timeBuf);
  }

  if (!accepted) {
    return FAST_SYNC_INTERVAL_MS;
  }
  if (_acceptedCount < FAST_SYNC_ACCEPT_COUNT) {
    _acceptedCount++;
  }
  return _acceptedCount < FAST_SYNC_ACCEPT_COUNT ? FAST_SYNC_INTERVAL_MS : SYNC_INTERVAL_MS;
}

uint32_t SystemTimeModule::onBurstFailed() {
  if (_consecutiveFailures < UINT8_MAX) {
    _consecutiveFailures++;
  }
  if (_consecutiveFailures == 2) {
    // Probably a network outage: the path may differ after reconnecting, start with a fresh baseline
    _filter.resetRttWindow();
    _acceptedCount = 0;
  }
  return _consecutiveFailures <= MAX_FAST_FAILURE_RETRIES ? FAILURE_RETRY_MS : FAILURE_BACKOFF_MS;
}

void SystemTimeModule::setSyncInProgress(bool inProgress, uint32_t nextDelayMs) {
  int64_t nextSyncMonoUs = _timeProvider.monotonicUs() + static_cast<int64_t>(nextDelayMs) * 1000LL;
  lockState();
  _syncInProgress = inProgress;
  if (!inProgress) {
    _hasNextSync = true;
    _nextSyncMonoUs = nextSyncMonoUs;
  }
  unlockState();
}

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

const char* SystemTimeModule::getConfiguredServer(uint8_t slot) const {
  switch (slot) {
  case 0:
    return _config.ntpServer1;
  case 1:
    return _config.ntpServer2;
  case 2:
    return _config.ntpServer3;
  default:
    return nullptr;
  }
}

void SystemTimeModule::loadFromPreferences() {
  _preferences.begin("ntp", true);

  char server1[65] = "";
  char server2[65] = "";
  char server3[65] = "";
  char timeZone[65] = "";

  size_t server1Read = _preferences.getBytes("server1", server1, sizeof(server1) - 1);
  size_t server2Read = _preferences.getBytes("server2", server2, sizeof(server2) - 1);
  size_t server3Read = _preferences.getBytes("server3", server3, sizeof(server3) - 1);
  size_t timeZoneRead = _preferences.getBytes("tz", timeZone, sizeof(timeZone) - 1);
  uint32_t syncIntervalMin = _preferences.getUInt("syncInt", 15);
  _config.syncIntervalMin = syncIntervalMin > 0 ? syncIntervalMin : 15;
  uint8_t syncModeVal = _preferences.getUChar("syncMode", static_cast<uint8_t>(NTP_SYNC_MODE_DEFAULT));
  _config.syncMode = (syncModeVal == static_cast<uint8_t>(NtpSyncMode::HIGH_PRECISION))
                         ? NtpSyncMode::HIGH_PRECISION
                         : NtpSyncMode::BUILTIN;

  _preferences.end();

  if (server1Read > 0) {
    strncpy(_config.ntpServer1, server1, sizeof(_config.ntpServer1) - 1);
    _config.ntpServer1[sizeof(_config.ntpServer1) - 1] = '\0';
  }
  if (server2Read > 0) {
    strncpy(_config.ntpServer2, server2, sizeof(_config.ntpServer2) - 1);
    _config.ntpServer2[sizeof(_config.ntpServer2) - 1] = '\0';
  }
  if (server3Read > 0) {
    strncpy(_config.ntpServer3, server3, sizeof(_config.ntpServer3) - 1);
    _config.ntpServer3[sizeof(_config.ntpServer3) - 1] = '\0';
  }
  if (timeZoneRead > 0) {
    strncpy(_config.timeZone, timeZone, sizeof(_config.timeZone) - 1);
    _config.timeZone[sizeof(_config.timeZone) - 1] = '\0';
  }
}

// ---------------------------------------------------------------------------
// Time access and status
// ---------------------------------------------------------------------------

bool SystemTimeModule::isTimeValid() const {
  return _hasValidTime || (_timeProvider.getCurrentUs() >= MIN_VALID_UNIX_US);
}

uint64_t SystemTimeModule::now() {
  return _timeProvider.getCurrentMs();
}

int SystemTimeModule::getTimeZoneOffset() const {
  int64_t nowUs = _timeProvider.getCurrentUs();
  if (nowUs < MIN_VALID_UNIX_US) {
    return 0;
  }

  time_t nowSec = static_cast<time_t>(nowUs / 1000000LL);
  struct tm localTime;
  if (localtime_r(&nowSec, &localTime) != nullptr) {
    return localTime.tm_isdst == 1 ? 7200 : 3600;
  }
  return 0;
}

bool SystemTimeModule::getEpochOffsetUs(int64_t& outOffsetUs) const {
  if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
    lockState();
    bool valid = _hpValid;
    int64_t offsetUs = _hpOffsetUs;
    unlockState();
    if (valid) {
      outOffsetUs = offsetUs;
      return true;
    }
  }

  // Fallback: offset of the system time (built-in SNTP), less precise
  int64_t monoUs = _timeProvider.monotonicUs();
  int64_t wallUs = _timeProvider.getCurrentUs();
  if (wallUs < MIN_VALID_UNIX_US) {
    return false;
  }
  outOffsetUs = wallUs - monoUs;
  return true;
}

void SystemTimeModule::notifyBuiltinSync(int64_t syncTimeUs) {
  if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
    return; // sync status reflects the high precision sync
  }
  unsigned long nowMillis = _timeProvider.millis();
  lockState();
  _lastSuccessSyncUs = syncTimeUs;
  _lastSuccessSyncMillis = nowMillis;
  _hasLastSuccessSync = true;
  unlockState();
}

NtpSyncMode SystemTimeModule::getSyncMode() const {
  return _config.syncMode;
}

bool SystemTimeModule::hasLastSuccessSync() const {
  lockState();
  bool result = _hasLastSuccessSync;
  unlockState();
  return result;
}

int64_t SystemTimeModule::getLastSuccessSyncUs() const {
  lockState();
  int64_t result = _lastSuccessSyncUs;
  unlockState();
  return result;
}

bool SystemTimeModule::isSyncInProgress() const {
  if (_config.syncMode != NtpSyncMode::HIGH_PRECISION) {
    return false;
  }
  lockState();
  bool result = _syncInProgress;
  unlockState();
  return result;
}

bool SystemTimeModule::getNextSyncInMs(unsigned long& outMs) const {
  if (!_isSyncEnabled) {
    return false;
  }

  if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
    lockState();
    bool inProgress = _syncInProgress;
    bool hasNextSync = _hasNextSync;
    int64_t nextSyncMonoUs = _nextSyncMonoUs;
    unlockState();

    if (inProgress) {
      return false;
    }
    if (!hasNextSync) {
      outMs = 0; // sync task is about to run the first burst
      return true;
    }
    int64_t remainingUs = nextSyncMonoUs - _timeProvider.monotonicUs();
    outMs = remainingUs > 0 ? static_cast<unsigned long>(remainingUs / 1000LL) : 0UL;
    return true;
  }

  lockState();
  bool hasLastSuccessSync = _hasLastSuccessSync;
  unsigned long lastSuccessSyncMillis = _lastSuccessSyncMillis;
  unlockState();

  if (!hasLastSuccessSync) {
    return false;
  }
  unsigned long intervalMs = static_cast<unsigned long>(_config.syncIntervalMin) * 60UL * 1000UL;
  unsigned long elapsed = _timeProvider.millis() - lastSuccessSyncMillis;
  outMs = (elapsed >= intervalMs) ? 0 : (intervalMs - elapsed);
  return true;
}

bool SystemTimeModule::hasLastSyncServer() const {
  return getLastSyncServerIp() != 0;
}

uint32_t SystemTimeModule::getLastSyncServerIp() const {
  lockState();
  uint32_t result = _lastSyncServerIp;
  unlockState();
  return result;
}

const char* SystemTimeModule::getLastSyncServerHost() const {
  lockState();
  uint32_t serverIp = _lastSyncServerIp;
  uint8_t serverSlot = _lastSyncServerSlot;
  unlockState();

  if (serverIp == 0) {
    return nullptr;
  }
  return getConfiguredServer(serverSlot);
}

bool SystemTimeModule::hasLastSyncRtt() const {
  lockState();
  bool result = _hasLastSyncRtt;
  unlockState();
  return result;
}

int64_t SystemTimeModule::getLastSyncRttUs() const {
  lockState();
  int64_t result = _lastSyncRttUs;
  unlockState();
  return result;
}

bool SystemTimeModule::hasLastSyncOffset() const {
  lockState();
  bool result = _hasLastSyncOffset;
  unlockState();
  return result;
}

int64_t SystemTimeModule::getLastSyncOffsetUs() const {
  lockState();
  int64_t result = _lastSyncOffsetUs;
  unlockState();
  return result;
}

int64_t SystemTimeModule::ntpBytesToUnixUs(const uint8_t* b) {
  uint32_t ntpSec = (static_cast<uint32_t>(b[0]) << 24) |
                    (static_cast<uint32_t>(b[1]) << 16) |
                    (static_cast<uint32_t>(b[2]) << 8) |
                    static_cast<uint32_t>(b[3]);
  uint32_t ntpFrac = (static_cast<uint32_t>(b[4]) << 24) |
                     (static_cast<uint32_t>(b[5]) << 16) |
                     (static_cast<uint32_t>(b[6]) << 8) |
                     static_cast<uint32_t>(b[7]);

  // NTP era 1 starts in 2036: timestamps with MSB = 0 belong to era 1
  uint64_t fullNtpSec = (ntpSec < 0x80000000U)
                            ? (static_cast<uint64_t>(ntpSec) + 0x100000000ULL)
                            : static_cast<uint64_t>(ntpSec);
  int64_t unixSec = static_cast<int64_t>(fullNtpSec - NTP_UNIX_EPOCH_DIFF);
  int64_t usec = static_cast<int64_t>((static_cast<uint64_t>(ntpFrac) * 1000000ULL) >> 32);
  return unixSec * 1000000LL + usec;
}
