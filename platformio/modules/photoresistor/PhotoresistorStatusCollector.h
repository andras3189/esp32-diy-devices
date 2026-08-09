#pragma once

#include <ArduinoJson.h>

#include "PhotoresistorModule.h"

class PhotoresistorStatusCollector {

public:
  PhotoresistorStatusCollector(PhotoresistorModule& photoresistorModule);
  void getStatus(JsonDocument& doc);

private:
  PhotoresistorModule& _photoresistorModule;
};
