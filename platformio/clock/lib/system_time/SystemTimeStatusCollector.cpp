#include "SystemTimeStatusCollector.h"

SystemTimeStatusCollector::SystemTimeStatusCollector(SystemTimeModule& systemTimeModule) : _systemTimeModule(systemTimeModule) {
}

void SystemTimeStatusCollector::getStatus(JsonDocument& doc) {
  doc["system"]["unixTimestamp"] = _systemTimeModule.now();
  doc["system"]["timeZoneOffset"] = _systemTimeModule.getTimeZoneOffset();
}
