#pragma once

#include <ArduinoJson.h>

#include "Sht40Module.h"
#include "collector/TelemetryCollector.h"

class Sht40TelemetryCollector : public TelemetryCollector {

public:
  explicit Sht40TelemetryCollector(Sht40Module& sht40Module);
  void getTelemetry(JsonDocument& doc) override;

private:
  Sht40Module& _sht40Module;
};
