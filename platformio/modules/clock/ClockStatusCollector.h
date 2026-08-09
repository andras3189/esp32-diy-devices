#pragma once

#include <ArduinoJson.h>

#include "ClockModule.h"

class ClockStatusCollector {

public:
  ClockStatusCollector(ClockModule& clockModule);
  void getStatus(JsonDocument& doc);

private:
  ClockModule& _clockModule;
};
