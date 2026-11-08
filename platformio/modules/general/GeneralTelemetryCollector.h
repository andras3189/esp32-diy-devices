#pragma once

#include <ArduinoJson.h>

#include "collector/TelemetryCollector.h"

class GeneralTelemetryCollector : public TelemetryCollector {

public:
  GeneralTelemetryCollector() = default;
  void getTelemetry(JsonDocument& doc) override;
};
