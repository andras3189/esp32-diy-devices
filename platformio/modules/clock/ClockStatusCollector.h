#pragma once

#include <ArduinoJson.h>

#include "ClockModule.h"
#include "collector/StatusCollector.h"

class ClockStatusCollector : public StatusCollector {

public:
  ClockStatusCollector(ClockModule& clockModule);
  void getStatus(JsonDocument& doc) override;

private:
  ClockModule& _clockModule;
};
