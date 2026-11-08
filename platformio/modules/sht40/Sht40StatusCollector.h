#pragma once

#include <ArduinoJson.h>

#include "Sht40Module.h"
#include "collector/StatusCollector.h"

class Sht40StatusCollector : public StatusCollector {

public:
  Sht40StatusCollector(Sht40Module& sht40Module);
  void getStatus(JsonDocument& doc) override;

private:
  Sht40Module& _sht40Module;
};
