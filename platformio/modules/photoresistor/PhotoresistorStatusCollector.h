#pragma once

#include <ArduinoJson.h>

#include "PhotoresistorModule.h"
#include "collector/StatusCollector.h"

class PhotoresistorStatusCollector : public StatusCollector {

public:
  PhotoresistorStatusCollector(PhotoresistorModule& photoresistorModule);
  void getStatus(JsonDocument& doc) override;

private:
  PhotoresistorModule& _photoresistorModule;
};
