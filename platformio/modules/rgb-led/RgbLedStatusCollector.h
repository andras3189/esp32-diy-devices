#pragma once

#include <ArduinoJson.h>

#include "RgbLedModule.h"
#include "collector/StatusCollector.h"

class RgbLedStatusCollector : public StatusCollector {

public:
  RgbLedStatusCollector(RgbLedModule& rgbLedModule);
  void getStatus(JsonDocument& doc) override;

private:
  RgbLedModule& _rgbLedModule;
};
