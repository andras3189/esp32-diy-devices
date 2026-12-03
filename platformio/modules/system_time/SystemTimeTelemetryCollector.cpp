#include "SystemTimeTelemetryCollector.h"

#include <stdio.h>

namespace {

double normalizeZeroMs(double valueMs) {
  return (valueMs > -0.005 && valueMs < 0.005) ? 0.0 : valueMs;
}

} // namespace

SystemTimeTelemetryCollector::SystemTimeTelemetryCollector(SystemTimeModule& systemTimeModule)
    : _systemTimeModule(systemTimeModule) {}

void SystemTimeTelemetryCollector::getTelemetry(JsonDocument& doc) {
  char buf[32];

  if (_systemTimeModule.hasLastSyncRtt()) {
    double rttMs = normalizeZeroMs(_systemTimeModule.getLastSyncRttUs() / 1000.0);
    snprintf(buf, sizeof(buf), "%.2f", rttMs);
    doc["rtt"] = serialized(buf);
  }

  if (_systemTimeModule.hasLastSyncOffset()) {
    double offsetMs = normalizeZeroMs(_systemTimeModule.getLastSyncOffsetUs() / 1000.0);
    snprintf(buf, sizeof(buf), "%.2f", offsetMs);
    doc["td"] = serialized(buf);
  }
}
