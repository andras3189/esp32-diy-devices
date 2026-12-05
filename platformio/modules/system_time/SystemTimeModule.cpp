#include "SystemTimeModule.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static constexpr time_t MIN_VALID_UNIX_TIMESTAMP = 1000000000L;
static constexpr int64_t MIN_VALID_UNIX_US = static_cast<int64_t>(MIN_VALID_UNIX_TIMESTAMP) * 1000000LL;
static constexpr uint64_t NTP_UNIX_EPOCH_DIFF = 2208988800ULL;

SystemTimeModule::SystemTimeModule(
    PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
    : _preferences(preferences), _timeProvider(timeProvider), _logger(logger) {}

void SystemTimeModule::setup(bool isAPMode) {
  loadFromPreferences();
  _isSyncEnabled = !isAPMode;

  if (!isAPMode) {
    if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
      _logger.printf("NTP mode=High Precision, interval=%u min, servers: [1]=%s, [2]=%s, [3]=%s\n",
                     static_cast<unsigned int>(_config.syncIntervalMin),
                     _config.ntpServer1,
                     _config.ntpServer2[0] != '\0' ? _config.ntpServer2 : "(none)",
                     _config.ntpServer3[0] != '\0' ? _config.ntpServer3 : "(none)");
      _initialSyncPending = true;
    } else {
      setupBuiltinSync();
    }
  }

  setenv("TZ", _config.timeZone, 1);
  tzset();
}

void SystemTimeModule::setupBuiltinSync() {
  uint32_t syncIntervalMs = static_cast<uint32_t>(_config.syncIntervalMin * 60UL * 1000UL);

  const char* s2 = _config.ntpServer2[0] != '\0' ? _config.ntpServer2 : nullptr;
  const char* s3 = _config.ntpServer3[0] != '\0' ? _config.ntpServer3 : nullptr;
  if (s2 == nullptr && s3 != nullptr) {
    s2 = s3;
    s3 = nullptr;
  }

  _logger.printf("NTP mode=Built-in, interval=%u min, servers: [1]=%s, [2]=%s, [3]=%s\n",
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

  if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
    loopHighPrecisionSync();
  } else {
    loopBuiltinSync();
  }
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

void SystemTimeModule::loopHighPrecisionSync() {
  if (!isNetworkConnected()) {
    if (_state != SyncState::IDLE) {
      abortSync();
    }
    return;
  }

  unsigned long nowMs = _timeProvider.millis();

  switch (_state) {
  case SyncState::IDLE:
    if (_initialSyncPending || (nowMs - _lastSyncMillis >= _nextSyncIntervalMs)) {
      _initialSyncPending = false;
      _bestRttUs = INT64_MAX;
      _bestOffsetUs = 0;
      if (!tryStartServerSlot(0)) {
        _lastSyncMillis = nowMs;
        _nextSyncIntervalMs = RETRY_INTERVAL_MS;
      }
    }
    break;

  case SyncState::SEND_PACKET:
    if (_sampleIndex == 0 || (nowMs - _stateTimestampMs >= SAMPLE_GAP_MS)) {
      sendNtpRequest();
    }
    break;

  case SyncState::WAIT_REPLY:
    checkNtpReply();
    break;
  }
}

bool SystemTimeModule::tryStartServerSlot(uint8_t startSlot) {
  for (uint8_t slot = startSlot; slot < MAX_SERVERS; ++slot) {
    const char* host = getConfiguredServer(slot);
    if (host == nullptr || host[0] == '\0') {
      continue;
    }

    uint32_t resolvedIp = 0;
    if (!resolveHost(host, resolvedIp) || resolvedIp == 0) {
      _logger.printf("NTP DNS resolve failed for [%u] %s\n", static_cast<unsigned int>(slot + 1), host);
      continue;
    }

    stopUdp();
    if (!beginUdp(NTP_LOCAL_PORT)) {
      _logger.printf("NTP UDP begin failed on port %u\n", static_cast<unsigned int>(NTP_LOCAL_PORT));
      continue;
    }

    _serverSlot = slot;
    _targetIp = resolvedIp;
    _sampleIndex = 0;
    _stateTimestampMs = _timeProvider.millis();
    _state = SyncState::SEND_PACKET;
    return true;
  }

  return false;
}

void SystemTimeModule::sendNtpRequest() {
  while (readUdpPacket(nullptr, 0) > 0) {
  }

  uint8_t packet[NTP_PACKET_SIZE];
  memset(packet, 0, sizeof(packet));
  packet[0] = 0x23; // LI=0, Version=4, Mode=3 (Client)

  _t1Us = _timeProvider.getCurrentUs();
  unixUsToNtpBytes(_t1Us, ++_requestSeq, _sentOriginToken);
  memcpy(&packet[40], _sentOriginToken, sizeof(_sentOriginToken));

  sendUdpPacket(_targetIp, NTP_PORT, packet, sizeof(packet));

  _stateTimestampMs = _timeProvider.millis();
  _state = SyncState::WAIT_REPLY;
}

void SystemTimeModule::checkNtpReply() {
  uint8_t packet[NTP_PACKET_SIZE];
  int packetSize = 0;
  while ((packetSize = readUdpPacket(packet, sizeof(packet))) > 0) {
    int64_t t4Us = _timeProvider.getCurrentUs();

    if (packetSize >= static_cast<int>(sizeof(packet))) {
      uint8_t li = (packet[0] >> 6) & 0x03;
      uint8_t mode = packet[0] & 0x07;
      uint8_t stratum = packet[1];
      bool originMatches = (memcmp(&packet[24], _sentOriginToken, sizeof(_sentOriginToken)) == 0);

      if (originMatches && li != 3 && (mode == 4 || mode == 5) && stratum > 0 && stratum < 16) {
        int64_t t2Us = ntpBytesToUnixUs(&packet[32]);
        int64_t t3Us = ntpBytesToUnixUs(&packet[40]);

        if (t2Us >= MIN_VALID_UNIX_US && t3Us >= t2Us) {
          int64_t rttUs = (t4Us - _t1Us) - (t3Us - t2Us);
          int64_t offsetUs = ((t2Us - _t1Us) + (t3Us - t4Us)) / 2;

          if (rttUs >= 0 && rttUs < _bestRttUs) {
            _bestRttUs = rttUs;
            _bestOffsetUs = offsetUs;
          }
          advanceSampleOrFinish();
          return;
        }
      }
      // Invalid or delayed packet from an earlier sample -> keep draining queued packets
    }
  }

  if (_timeProvider.millis() - _stateTimestampMs >= PACKET_TIMEOUT_MS) {
    advanceSampleOrFinish();
  }
}

void SystemTimeModule::advanceSampleOrFinish() {
  _sampleIndex++;
  _stateTimestampMs = _timeProvider.millis();

  if (_sampleIndex >= SAMPLES_PER_SYNC) {
    finishServerBurst();
  } else {
    _state = SyncState::SEND_PACKET;
  }
}

void SystemTimeModule::finishServerBurst() {
  stopUdp();

  if (_bestRttUs == INT64_MAX) {
    _logger.printf("NTP no reply from [%u], trying fallback\n", static_cast<unsigned int>(_serverSlot + 1));
    if (tryStartServerSlot(_serverSlot + 1)) {
      return;
    }

    _state = SyncState::IDLE;
    _lastSyncMillis = _timeProvider.millis();
    _nextSyncIntervalMs = RETRY_INTERVAL_MS;
    return;
  }

  _state = SyncState::IDLE;
  _lastSyncMillis = _timeProvider.millis();

  int64_t currentUsBeforeSync = _timeProvider.getCurrentUs();
  int64_t correctedUs = currentUsBeforeSync + _bestOffsetUs;
  if (correctedUs < MIN_VALID_UNIX_US) {
    _nextSyncIntervalMs = RETRY_INTERVAL_MS;
    return;
  }

  if (_hasValidTime && _hasBaselineRtt) {
    int64_t outlierThresholdUs = _baselineRttUs * 2 + RTT_OUTLIER_MARGIN_US;
    if (_bestRttUs > outlierThresholdUs && _consecutiveRttSkips < MAX_CONSECUTIVE_RTT_SKIPS) {
      _consecutiveRttSkips++;
      _logger.printf(
          "NTP sync skipped (%u/%u): RTT=%.2f ms > threshold=%.2f ms (baseline=%.2f ms), retrying in 60s\n",
          static_cast<unsigned int>(_consecutiveRttSkips),
          static_cast<unsigned int>(MAX_CONSECUTIVE_RTT_SKIPS),
          _bestRttUs / 1000.0,
          outlierThresholdUs / 1000.0,
          _baselineRttUs / 1000.0);
      _nextSyncIntervalMs = RETRY_INTERVAL_MS;
      return;
    }
  }

  bool forcedAfterMaxSkips = (_consecutiveRttSkips >= MAX_CONSECUTIVE_RTT_SKIPS);
  _consecutiveRttSkips = 0;
  if (!_hasBaselineRtt || forcedAfterMaxSkips) {
    _baselineRttUs = _bestRttUs;
    _hasBaselineRtt = true;
  } else if (_bestRttUs < _baselineRttUs) {
    _baselineRttUs = (_baselineRttUs + _bestRttUs * 3) / 4;
  } else {
    _baselineRttUs = (_baselineRttUs * 3 + _bestRttUs) / 4;
  }

  bool hadValidClockBeforeSync = currentUsBeforeSync >= MIN_VALID_UNIX_US;
  _timeProvider.setCurrentUs(correctedUs);

  _lastSuccessSyncUs = correctedUs;
  _lastSuccessSyncMillis = _lastSyncMillis;
  _hasLastSuccessSync = true;
  _lastSyncServerIp = _targetIp;
  _lastSyncServerSlot = _serverSlot;

  _lastSyncRttUs = _bestRttUs;
  _hasLastSyncRtt = true;
  if (hadValidClockBeforeSync) {
    _lastSyncOffsetUs = _bestOffsetUs;
    _hasLastSyncOffset = true;
  }

  bool wasFirstSync = !_hasValidTime;
  _hasValidTime = true;

  if (wasFirstSync) {
    _nextSyncIntervalMs = RETRY_INTERVAL_MS;
  } else {
    _nextSyncIntervalMs = static_cast<unsigned long>(_config.syncIntervalMin) * 60UL * 1000UL;
  }

  _logger.printf("NTP synced from [%u]: best RTT=%.2f ms, offset=%.2f ms\n",
                 static_cast<unsigned int>(_serverSlot + 1),
                 _bestRttUs / 1000.0,
                 _bestOffsetUs / 1000.0);

  if (wasFirstSync) {
    time_t currentSec = static_cast<time_t>(correctedUs / 1000000LL);
    struct tm timeinfo;
    localtime_r(&currentSec, &timeinfo);
    _logger.printf("Current time: %s", asctime(&timeinfo));
  }
}

void SystemTimeModule::abortSync() {
  stopUdp();
  _state = SyncState::IDLE;
  if (!_hasValidTime) {
    _initialSyncPending = true;
  }
}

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

void SystemTimeModule::notifyBuiltinSync(int64_t syncTimeUs) {
  _lastSuccessSyncUs = syncTimeUs;
  _lastSuccessSyncMillis = _timeProvider.millis();
  _hasLastSuccessSync = true;
}

NtpSyncMode SystemTimeModule::getSyncMode() const {
  return _config.syncMode;
}

bool SystemTimeModule::hasLastSuccessSync() const {
  return _hasLastSuccessSync;
}

int64_t SystemTimeModule::getLastSuccessSyncUs() const {
  return _lastSuccessSyncUs;
}

bool SystemTimeModule::isSyncInProgress() const {
  return _config.syncMode == NtpSyncMode::HIGH_PRECISION && _state != SyncState::IDLE;
}

bool SystemTimeModule::getNextSyncInMs(unsigned long& outMs) const {
  if (!_isSyncEnabled) {
    return false;
  }

  if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
    if (_state != SyncState::IDLE) {
      return false;
    }
    if (_initialSyncPending) {
      outMs = 0;
      return true;
    }
    unsigned long elapsed = _timeProvider.millis() - _lastSyncMillis;
    outMs = (elapsed >= _nextSyncIntervalMs) ? 0 : (_nextSyncIntervalMs - elapsed);
    return true;
  }

  if (!_hasLastSuccessSync) {
    return false;
  }
  unsigned long intervalMs = static_cast<unsigned long>(_config.syncIntervalMin) * 60UL * 1000UL;
  unsigned long elapsed = _timeProvider.millis() - _lastSuccessSyncMillis;
  outMs = (elapsed >= intervalMs) ? 0 : (intervalMs - elapsed);
  return true;
}

bool SystemTimeModule::hasLastSyncServer() const {
  return _lastSyncServerIp != 0;
}

uint32_t SystemTimeModule::getLastSyncServerIp() const {
  return _lastSyncServerIp;
}

const char* SystemTimeModule::getLastSyncServerHost() const {
  if (_lastSyncServerIp == 0) {
    return nullptr;
  }
  return getConfiguredServer(_lastSyncServerSlot);
}

bool SystemTimeModule::hasLastSyncRtt() const {
  return _hasLastSyncRtt;
}

int64_t SystemTimeModule::getLastSyncRttUs() const {
  return _lastSyncRttUs;
}

bool SystemTimeModule::hasLastSyncOffset() const {
  return _hasLastSyncOffset;
}

int64_t SystemTimeModule::getLastSyncOffsetUs() const {
  return _lastSyncOffsetUs;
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

  uint64_t fullNtpSec = (ntpSec < 0x80000000U)
                            ? (static_cast<uint64_t>(ntpSec) + 0x100000000ULL)
                            : static_cast<uint64_t>(ntpSec);
  int64_t unixSec = static_cast<int64_t>(fullNtpSec - NTP_UNIX_EPOCH_DIFF);
  int64_t usec = static_cast<int64_t>((static_cast<uint64_t>(ntpFrac) * 1000000ULL) >> 32);
  return unixSec * 1000000LL + usec;
}

void SystemTimeModule::unixUsToNtpBytes(int64_t unixUs, uint32_t seq, uint8_t* out) {
  uint64_t unixSec = (unixUs > 0) ? static_cast<uint64_t>(unixUs / 1000000LL) : 0ULL;
  uint64_t usec = (unixUs > 0) ? static_cast<uint64_t>(unixUs % 1000000LL) : 0ULL;

  uint32_t ntpSec = static_cast<uint32_t>(unixSec + NTP_UNIX_EPOCH_DIFF);
  uint32_t ntpFrac = static_cast<uint32_t>((usec << 32) / 1000000ULL);
  ntpFrac = (ntpFrac & 0xFFFF0000U) | (seq & 0xFFFFU);

  out[0] = static_cast<uint8_t>((ntpSec >> 24) & 0xFF);
  out[1] = static_cast<uint8_t>((ntpSec >> 16) & 0xFF);
  out[2] = static_cast<uint8_t>((ntpSec >> 8) & 0xFF);
  out[3] = static_cast<uint8_t>(ntpSec & 0xFF);
  out[4] = static_cast<uint8_t>((ntpFrac >> 24) & 0xFF);
  out[5] = static_cast<uint8_t>((ntpFrac >> 16) & 0xFF);
  out[6] = static_cast<uint8_t>((ntpFrac >> 8) & 0xFF);
  out[7] = static_cast<uint8_t>(ntpFrac & 0xFF);
}
