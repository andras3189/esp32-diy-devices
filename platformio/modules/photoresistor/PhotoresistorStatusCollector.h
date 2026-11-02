#pragma once

#ifndef UNIT_TEST
#include <ArduinoJson.h>

#include "PhotoresistorModule.h"
#include "StatusCollector.h"

class PhotoresistorStatusCollector : public StatusCollector {

public:
  PhotoresistorStatusCollector(PhotoresistorModule& photoresistorModule);
  void getStatus(JsonDocument& doc) override;

private:
  PhotoresistorModule& _photoresistorModule;
};
#endif
