#pragma once

#include <ArduinoJson.h>

#include "Sht40Module.h"

class Sht40StatusCollector {

public:
  Sht40StatusCollector(Sht40Module& sht40Module);
  void getStatus(JsonDocument& doc);

private:
  Sht40Module& _sht40Module;
};
