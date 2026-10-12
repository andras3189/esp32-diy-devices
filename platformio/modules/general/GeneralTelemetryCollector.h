#pragma once

#include <ArduinoJson.h>

#include "TelemetryCollector.h"

class GeneralTelemetryCollector : public TelemetryCollector {

public:
  GeneralTelemetryCollector() = default;
  void getTelemetry(JsonDocument& doc) override;
};
