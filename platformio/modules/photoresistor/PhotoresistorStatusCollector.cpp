#ifndef UNIT_TEST
#include "PhotoresistorStatusCollector.h"

PhotoresistorStatusCollector::PhotoresistorStatusCollector(PhotoresistorModule& photoresistorModule)
    : _photoresistorModule(photoresistorModule) {
}

void PhotoresistorStatusCollector::getStatus(JsonDocument& doc) {
  uint16_t value = _photoresistorModule.getValue();
  if (_photoresistorModule.getValue() == 65535) {
    doc["lightSensor"]["value"] = nullptr;
  } else {
    doc["lightSensor"]["value"] = value;
  }
}
#endif
