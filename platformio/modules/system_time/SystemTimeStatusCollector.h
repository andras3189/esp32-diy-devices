#pragma once

#include <ArduinoJson.h>

#include "StatusCollector.h"
#include "SystemTimeModule.h"

class SystemTimeStatusCollector : public StatusCollector {

public:
  SystemTimeStatusCollector(SystemTimeModule& systemTimeModule);
  void getStatus(JsonDocument& doc) override;

private:
  SystemTimeModule& _systemTimeModule;
};
