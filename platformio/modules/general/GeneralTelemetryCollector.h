#pragma once

#include <ArduinoJson.h>

#include "GeneralModule.h"
#include "collector/TelemetryCollector.h"

class GeneralTelemetryCollector : public TelemetryCollector {

public:
  explicit GeneralTelemetryCollector(const GeneralModule& generalModule);
  void getTelemetry(JsonDocument& doc) override;

private:
  const GeneralModule& _generalModule;
};
