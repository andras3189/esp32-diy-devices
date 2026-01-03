#include "ClockStatusCollector.h"

ClockStatusCollector::ClockStatusCollector(ClockModule& clockModule) : _clockModule(clockModule) {
}

void ClockStatusCollector::getStatus(JsonDocument& doc) {
  doc["clock"]["unixTimestamp"] = _clockModule.getUnixTimestamp();
  doc["clock"]["timeZone"] = _clockModule.getTimeZone();
  doc["clock"]["brightness"] = _clockModule.getBrightness();
}
