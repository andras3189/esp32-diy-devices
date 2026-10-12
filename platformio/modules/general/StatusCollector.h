#pragma once

#include <ArduinoJson.h>

class StatusCollector {

public:
  virtual ~StatusCollector() = default;
  virtual void getStatus(JsonDocument& doc) = 0;
};
