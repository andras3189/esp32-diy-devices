#pragma once

#include <ArduinoJson.h>

#include "SystemTimeModule.h"
#include "collector/TelemetryCollector.h"

class SystemTimeTelemetryCollector : public TelemetryCollector {

public:
  explicit SystemTimeTelemetryCollector(SystemTimeModule& systemTimeModule);
  void getTelemetry(JsonDocument& doc) override;

private:
  SystemTimeModule& _systemTimeModule;
};
