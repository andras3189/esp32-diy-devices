#include "ClockStatusCollector.h"

ClockStatusCollector::ClockStatusCollector(ClockModule& clockModule) : _clockModule(clockModule) {
}

void ClockStatusCollector::getStatus(JsonDocument& doc) {
  doc["clock"]["brightness"] = _clockModule.getBrightness();
}
