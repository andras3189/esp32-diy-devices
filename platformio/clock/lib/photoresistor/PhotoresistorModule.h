#pragma once

#include <cmath>

#include "PhotoresistorConfig.h"
#include "PhotoresistorEventListener.h"

class PhotoresistorModule {
public:
  PhotoresistorModule(const PhotoresistorConfig& config);
  void loop();
  void setEventListener(PhotoresistorEventListener* listener) {
    _eventListener = listener;
  }

  uint16_t getValue() const { return _value; }

private:
  PhotoresistorConfig _config;
  PhotoresistorEventListener* _eventListener = nullptr;
  unsigned long _lastSensorLoop = 0;

  uint16_t _value = 65535;

};