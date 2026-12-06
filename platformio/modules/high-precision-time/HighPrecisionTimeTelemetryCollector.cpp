#include "HighPrecisionTimeTelemetryCollector.h"

#include <stdio.h>

namespace {

double normalizeZeroMs(double valueMs) {
  return (valueMs > -0.005 && valueMs < 0.005) ? 0.0 : valueMs;
}

} // namespace

HighPrecisionTimeTelemetryCollector::HighPrecisionTimeTelemetryCollector(const HighPrecisionTimeModule& highPrecisionTimeModule)
    : _highPrecisionTimeModule(highPrecisionTimeModule) {}

void HighPrecisionTimeTelemetryCollector::getTelemetry(JsonDocument& doc) {
  char buf[32];

  if (_highPrecisionTimeModule.hasLastSyncRtt()) {
    double rttMs = normalizeZeroMs(_highPrecisionTimeModule.getLastSyncRttUs() / 1000.0);
    snprintf(buf, sizeof(buf), "%.2f", rttMs);
    doc["rtt"] = serialized(buf);
  }

  if (_highPrecisionTimeModule.hasLastSyncOffset()) {
    double offsetMs = normalizeZeroMs(_highPrecisionTimeModule.getLastSyncOffsetUs() / 1000.0);
    snprintf(buf, sizeof(buf), "%.2f", offsetMs);
    doc["td"] = serialized(buf);
  }
}
