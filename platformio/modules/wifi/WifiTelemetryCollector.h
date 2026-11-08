#pragma once

#include <ArduinoJson.h>

#include "collector/TelemetryCollector.h"
#include "WifiModule.h"

class WifiTelemetryCollector : public TelemetryCollector {

public:
  explicit WifiTelemetryCollector(WifiModule& wifiModule);
  void getTelemetry(JsonDocument& doc) override;

private:
  WifiModule& _wifiModule;
};
