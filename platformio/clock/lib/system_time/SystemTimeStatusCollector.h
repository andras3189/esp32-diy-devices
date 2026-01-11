#pragma once

#include <ArduinoJson.h>

#include "SystemTimeModule.h"

class SystemTimeStatusCollector {

public:
  SystemTimeStatusCollector(SystemTimeModule& systemTimeModule);
  void getStatus(JsonDocument& doc);

private:
  SystemTimeModule& _systemTimeModule;
};
