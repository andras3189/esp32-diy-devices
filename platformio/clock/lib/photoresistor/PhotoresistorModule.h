#pragma once

#include <cmath>

class PhotoresistorModule {
public:
  PhotoresistorModule(int inputPin, unsigned long loopInterval);
  void loop();

  uint16_t getValue() const { return _value; }

private:
  unsigned long _loopInterval;
  unsigned long _lastSensorLoop = 0;

  int _inputPin;
  uint16_t _value = 65535;

};