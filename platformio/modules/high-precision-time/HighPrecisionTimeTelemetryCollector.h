#pragma once

#include <ArduinoJson.h>

#include "HighPrecisionTimeModule.h"
#include "collector/TelemetryCollector.h"

class HighPrecisionTimeTelemetryCollector : public TelemetryCollector {

public:
  explicit HighPrecisionTimeTelemetryCollector(const HighPrecisionTimeModule& highPrecisionTimeModule);
  void getTelemetry(JsonDocument& doc) override;

private:
  const HighPrecisionTimeModule& _highPrecisionTimeModule;
};
