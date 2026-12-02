#include "SystemTimeModule.h"

#include <time.h>
#include <esp_sntp.h>

static constexpr time_t MIN_VALID_UNIX_TIMESTAMP = 1000000000L;

SystemTimeModule::SystemTimeModule(TimeProvider& timeProvider) : _timeProvider(timeProvider) {}

void SystemTimeModule::setup(bool isAPMode) {
  loadFromPreferences();

  if (!isAPMode) {
    sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);

    uint32_t si = sntp_get_sync_interval();
    Serial.printf("Default sync interval: %u ms, configuring: %u min (%u ms)\n", (unsigned int)si, (unsigned int)_config.syncIntervalMin, (unsigned int)(_config.syncIntervalMin * 60 * 1000));
    sntp_set_sync_interval(_config.syncIntervalMin * 60 * 1000);

    const char* s2 = _config.ntpServer2[0] != '\0' ? _config.ntpServer2 : nullptr;
    const char* s3 = _config.ntpServer3[0] != '\0' ? _config.ntpServer3 : nullptr;
    if (s2 == nullptr && s3 != nullptr) {
      s2 = s3;
      s3 = nullptr;
    }

    Serial.printf("NTP servers: [1]=%s, [2]=%s, [3]=%s\n",
                  _config.ntpServer1,
                  s2 != nullptr ? s2 : "(none)",
                  s3 != nullptr ? s3 : "(none)");
    configTime(0, 0, _config.ntpServer1, s2, s3);
  }
  setenv("TZ", _config.timeZone, 1);
  tzset();
}

void SystemTimeModule::loop(bool isAPMode) {
  if (isAPMode) {
    return;
  }

  if (_hasValidTime) {
    return;
  }
  if (millis() - _lastCheck > CHECK_INTERVAL) {

    time_t unixTimestamp;

    if ((unixTimestamp = time(nullptr)) >= MIN_VALID_UNIX_TIMESTAMP) {
      Serial.println("Time set from ntp server");

      time_t now = time(nullptr);
      struct tm timeinfo;
      localtime_r(&now, &timeinfo);

      Serial.print("Current time: ");
      Serial.println(asctime(&timeinfo));
      _hasValidTime = true;
    }

    _lastCheck = millis();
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
  return time(nullptr) >= MIN_VALID_UNIX_TIMESTAMP;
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