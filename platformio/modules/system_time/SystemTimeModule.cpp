#include "SystemTimeModule.h"

#include <time.h>

static constexpr time_t MIN_VALID_UNIX_TIMESTAMP = 1000000000L;

SystemTimeModule::SystemTimeModule(const SystemTimeConfig& config) : _config(config) {}

bool SystemTimeModule::setup(WifiModule& wifiModule) {
  configTime(0, 0, _config.ntpServer1, _config.ntpServer2);
  setenv("TZ", _config.timeZone, 1);
  tzset();

  static constexpr int MAX_ATTEMPTS = 10;
  int failures = 0;
  time_t unixTimestamp;

  while ((unixTimestamp = time(nullptr)) < MIN_VALID_UNIX_TIMESTAMP && failures < MAX_ATTEMPTS) {
    Serial.printf("Loading system time from ntp server failed %d time%s\n", failures + 1, failures == 0 ? "" : "s");
    delay(1000);
    wifiModule.loop();
    failures++;
  }

  if (unixTimestamp < MIN_VALID_UNIX_TIMESTAMP) {
    Serial.println("Time not set from ntp server, continuing without valid system time");
    return false;
  }

  Serial.println("Time set from ntp server");

  time_t now = time(nullptr);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);

  Serial.print("Current time: ");
  Serial.println(asctime(&timeinfo));

  return true;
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