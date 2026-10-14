#pragma once

#include <Arduino.h>

class FactoryResetModule {
public:
  FactoryResetModule(uint8_t ledPin, unsigned long millisToRestart);

  void checkAndPerformFactoryReset(int buttonPin);
  void factoryReset();

private:
  uint8_t _ledPin;
  unsigned long _millisToRestart;
};
