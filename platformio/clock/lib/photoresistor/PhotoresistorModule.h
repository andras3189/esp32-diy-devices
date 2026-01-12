#pragma once

#include <cmath>

#include "PhotoresistorConfig.h"

class PhotoresistorModule {
public:
  PhotoresistorModule(const PhotoresistorConfig& config);
  void loop();

  uint16_t getValue() const { return _value; }

private:
  PhotoresistorConfig _config;
  unsigned long _lastSensorLoop = 0;

  uint16_t _value = 65535;

};