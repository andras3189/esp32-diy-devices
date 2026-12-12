#include "SystemTimeModule.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static constexpr int64_t MIN_VALID_UNIX_US = 1000000000LL * 1000000LL;

SystemTimeModule::SystemTimeModule(
    PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
    : _preferences(preferences), _timeProvider(timeProvider), _logger(logger) {}

void SystemTimeModule::setup(bool isAPMode) {
  loadFromPreferences();
  _isSyncEnabled = !isAPMode;

  if (!isAPMode) {
    setupBuiltinSync();
  }

  // After setupBuiltinSync(): Arduino's configTime() overwrites TZ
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

  _logger.info("NTP built-in sync, interval=%u min, servers: [1]=%s, [2]=%s, [3]=%s",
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
      _logger.info("Time set from built-in NTP");
      time_t nowSec = static_cast<time_t>(nowUs / 1000000LL);
      struct tm timeinfo;
      localtime_r(&nowSec, &timeinfo);
      _logger.info("Current time: %s", asctime(&timeinfo));
      _hasValidTime = true;
    }
    _lastBuiltinCheckMs = nowMs;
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
  unsigned long nowMillis = _timeProvider.millis();
  lockState();
  _lastSuccessSyncUs = syncTimeUs;
  _lastSuccessSyncMillis = nowMillis;
  _hasLastSuccessSync = true;
  unlockState();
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

bool SystemTimeModule::getNextSyncInMs(unsigned long& outMs) const {
  if (!_isSyncEnabled) {
    return false;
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
