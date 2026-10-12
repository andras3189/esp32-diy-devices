#include "Sht40TelemetryCollector.h"

Sht40TelemetryCollector::Sht40TelemetryCollector(Sht40Module& sht40Module) : _sht40Module(sht40Module) {}

void Sht40TelemetryCollector::getTelemetry(JsonDocument& doc) {
  doc["sht40_errors"] = _sht40Module.getErrorCount();
}
