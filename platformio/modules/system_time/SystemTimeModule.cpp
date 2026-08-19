#include "SystemTimeModule.h"

#include <time.h>

static constexpr time_t MIN_VALID_UNIX_TIMESTAMP = 1000000000L;

SystemTimeModule::SystemTimeModule() {}

void SystemTimeModule::setup(bool isAPMode) {
  loadFromPreferences();

  if (!isAPMode) {
    configTime(0, 0, _config.ntpServer1, _config.ntpServer2, _config.ntpServer3);
  }
  setenv("TZ", _config.timeZone, 1);
  tzset();
}

void SystemTimeModule::loop(bool isAPMode) {
  if (isAPMode) {
    return;
  }
  if (millis() - _lastCheck > CHECK_INTERVAL) {

    time_t unixTimestamp;

    if ((unixTimestamp = time(nullptr)) >= MIN_VALID_UNIX_TIMESTAMP) {
      if (!_hasValidTime) {
        Serial.println("Time set from ntp server");

        time_t now = time(nullptr);
        struct tm timeinfo;
        localtime_r(&now, &timeinfo);

        Serial.print("Current time: ");
        Serial.println(asctime(&timeinfo));
        _hasValidTime = true;
      }
    } else {
      if (_hasValidTime) {
        Serial.println("Invalid time set from ntp server");
        _hasValidTime = false;
      }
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

time_t SystemTimeModule::now() const {
  return time(nullptr);
}

int SystemTimeModule::getTimeZoneOffset() const {
  struct tm localTime;
  if (getLocalTime(&localTime, 0)) {
    return localTime.tm_isdst == 1 ? 7200 : 3600;
  }
  return 0;
}