#include "SystemTimeModule.h"

#include <WiFi.h>
#include <esp_sntp.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

static constexpr time_t MIN_VALID_UNIX_TIMESTAMP = 1000000000L;
static constexpr int64_t MIN_VALID_UNIX_US = static_cast<int64_t>(MIN_VALID_UNIX_TIMESTAMP) * 1000000LL;
static constexpr uint64_t NTP_UNIX_EPOCH_DIFF = 2208988800ULL;

SystemTimeModule::SystemTimeModule(TimeProvider& timeProvider) : _timeProvider(timeProvider) {}

void SystemTimeModule::setup(bool isAPMode) {
  loadFromPreferences();

  if (!isAPMode) {
    if (_config.syncMode == NtpSyncMode::HIGH_PRECISION) {
      Serial.printf("NTP mode=High Precision, interval=%u min, servers: [1]=%s, [2]=%s, [3]=%s\n",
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
  sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
  sntp_set_sync_interval(static_cast<uint32_t>(_config.syncIntervalMin * 60UL * 1000UL));

  const char* s2 = _config.ntpServer2[0] != '\0' ? _config.ntpServer2 : nullptr;
  const char* s3 = _config.ntpServer3[0] != '\0' ? _config.ntpServer3 : nullptr;
  if (s2 == nullptr && s3 != nullptr) {
    s2 = s3;
    s3 = nullptr;
  }

  Serial.printf("NTP mode=Built-in, interval=%u min, servers: [1]=%s, [2]=%s, [3]=%s\n",
                static_cast<unsigned int>(_config.syncIntervalMin),
                _config.ntpServer1,
                s2 != nullptr ? s2 : "(none)",
                s3 != nullptr ? s3 : "(none)");
  configTime(0, 0, _config.ntpServer1, s2, s3);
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
    time_t nowSec = time(nullptr);
    if (nowSec >= MIN_VALID_UNIX_TIMESTAMP) {
      Serial.println("Time set from built-in NTP");
      struct tm timeinfo;
      localtime_r(&nowSec, &timeinfo);
      Serial.print("Current time: ");
      Serial.print(asctime(&timeinfo));
      _hasValidTime = true;
    }
    _lastBuiltinCheckMs = nowMs;
  }
}

void SystemTimeModule::loopHighPrecisionSync() {
  if (WiFi.status() != WL_CONNECTED) {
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

    IPAddress resolvedIp;
    if (!resolvedIp.fromString(host) && WiFi.hostByName(host, resolvedIp) != 1) {
      Serial.printf("NTP DNS resolve failed for [%u] %s\n", static_cast<unsigned int>(slot + 1), host);
      continue;
    }

    if (_slotIp[slot] != resolvedIp) {
      _slotIp[slot] = resolvedIp;
      _minRttPerSlotUs[slot] = INT64_MAX;
    }

    _serverSlot = slot;
    _targetIp = resolvedIp;
    _sampleIndex = 0;
    _udp.stop();
    _udp.begin(NTP_LOCAL_PORT);
    _stateTimestampMs = _timeProvider.millis();
    _state = SyncState::SEND_PACKET;
    return true;
  }

  return false;
}

void SystemTimeModule::sendNtpRequest() {
  while (_udp.parsePacket() > 0) {
    _udp.flush();
  }

  uint8_t packet[48];
  memset(packet, 0, sizeof(packet));
  packet[0] = 0x23; // LI=0, Version=4, Mode=3 (Client)

  _t1Us = getSystemTimeUs();
  unixUsToNtpBytes(_t1Us, ++_requestSeq, _sentOriginToken);
  memcpy(&packet[40], _sentOriginToken, sizeof(_sentOriginToken));

  _udp.beginPacket(_targetIp, NTP_PORT);
  _udp.write(packet, sizeof(packet));
  _udp.endPacket();

  _stateTimestampMs = _timeProvider.millis();
  _state = SyncState::WAIT_REPLY;
}

void SystemTimeModule::checkNtpReply() {
  int packetSize = _udp.parsePacket();
  if (packetSize > 0) {
    int64_t t4Us = getSystemTimeUs();
    uint8_t packet[48];

    if (packetSize >= static_cast<int>(sizeof(packet))) {
      _udp.read(packet, sizeof(packet));
      _udp.flush();

      uint8_t mode = packet[0] & 0x07;
      uint8_t stratum = packet[1];
      bool originMatches = (memcmp(&packet[24], _sentOriginToken, sizeof(_sentOriginToken)) == 0);

      if (originMatches && (mode == 4 || mode == 5) && stratum > 0 && stratum < 16) {
        int64_t t2Us = ntpBytesToUnixUs(&packet[32]);
        int64_t t3Us = ntpBytesToUnixUs(&packet[40]);

        if (t3Us >= MIN_VALID_UNIX_US) {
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
      // Érvénytelen vagy korábbi megkésett csomag -> várunk tovább a saját válaszunkra
    } else {
      _udp.flush();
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
  _udp.stop();

  // Ha erről a szerverről egyetlen válasz sem jött, próbáljuk a következő slotot
  if (_bestRttUs == INT64_MAX) {
    Serial.printf("NTP no reply from [%u], trying fallback\n", static_cast<unsigned int>(_serverSlot + 1));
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

  int64_t& slotMinRttUs = _minRttPerSlotUs[_serverSlot];
  if (_bestRttUs < slotMinRttUs) {
    slotMinRttUs = _bestRttUs;
  }
  int64_t jitterUs = _bestRttUs - slotMinRttUs;

  // Ha már van érvényes óránk, és a szerver alap RTT-jéhez képest nagy a jitter, nem rontjuk el az órát
  if (_hasValidTime && jitterUs > MAX_ACCEPTABLE_JITTER_US) {
    Serial.printf("NTP sync skipped: RTT=%.2f ms, minRTT=%.2f ms, jitter=%.2f ms, retrying in 60s\n",
                  _bestRttUs / 1000.0, slotMinRttUs / 1000.0, jitterUs / 1000.0);
    slotMinRttUs += MIN_RTT_RELAX_ON_SKIP_US;
    _nextSyncIntervalMs = RETRY_INTERVAL_MS;
    return;
  }

  int64_t correctedUs = getSystemTimeUs() + _bestOffsetUs;
  if (correctedUs < MIN_VALID_UNIX_US) {
    _nextSyncIntervalMs = RETRY_INTERVAL_MS;
    return;
  }

  struct timeval tv;
  tv.tv_sec = static_cast<time_t>(correctedUs / 1000000LL);
  tv.tv_usec = static_cast<suseconds_t>(correctedUs % 1000000LL);
  settimeofday(&tv, nullptr);

  bool wasFirstSync = !_hasValidTime;
  _hasValidTime = true;

  // Első szinkron után 60 mp-cel kérünk egy megerősítő mérést, utána normál intervallum
  if (wasFirstSync) {
    _nextSyncIntervalMs = RETRY_INTERVAL_MS;
  } else {
    _nextSyncIntervalMs = static_cast<unsigned long>(_config.syncIntervalMin) * 60UL * 1000UL;
  }

  Serial.printf("NTP synced from [%u]: best RTT=%.2f ms (min=%.2f ms, jitter=%.2f ms), offset=%.2f ms\n",
                static_cast<unsigned int>(_serverSlot + 1),
                _bestRttUs / 1000.0,
                slotMinRttUs / 1000.0,
                jitterUs / 1000.0,
                _bestOffsetUs / 1000.0);

  if (wasFirstSync) {
    time_t currentSec = tv.tv_sec;
    struct tm timeinfo;
    localtime_r(&currentSec, &timeinfo);
    Serial.print("Current time: ");
    Serial.print(asctime(&timeinfo));
  }
}

void SystemTimeModule::abortSync() {
  _udp.stop();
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
  _config.syncIntervalMin = _preferences.getUInt("syncInt", 15);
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
  return _hasValidTime || (time(nullptr) >= MIN_VALID_UNIX_TIMESTAMP);
}

uint64_t SystemTimeModule::now() {
  return _timeProvider.getCurrentMs();
}

int SystemTimeModule::getTimeZoneOffset() const {
  struct tm localTime;
  if (getLocalTime(&localTime, 0)) {
    return localTime.tm_isdst == 1 ? 7200 : 3600;
  }
  return 0;
}

int64_t SystemTimeModule::getSystemTimeUs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return static_cast<int64_t>(tv.tv_sec) * 1000000LL + tv.tv_usec;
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
