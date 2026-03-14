#pragma once

#include <ArduinoJson.h>

#include "RgbLedModule.h"

class RgbLedStatusCollector {

public:
  RgbLedStatusCollector(RgbLedModule& rgbLedModule);
  void getStatus(JsonDocument& doc);

private:
  RgbLedModule& _rgbLedModule;
};
