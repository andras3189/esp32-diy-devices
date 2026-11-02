#pragma once

#include <ArduinoJson.h>

class TelemetryCollector {

public:
  virtual ~TelemetryCollector() = default;
  virtual void getTelemetry(JsonDocument& doc) = 0;
};
