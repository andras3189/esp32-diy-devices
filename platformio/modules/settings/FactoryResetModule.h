#pragma once

#include <Arduino.h>

#include "log/Logger.h"

class FactoryResetModule {
public:
  FactoryResetModule(uint8_t ledPin, unsigned long millisToRestart, Logger& logger);

  void checkAndPerformFactoryReset(int buttonPin);
  void factoryReset();

private:
  uint8_t _ledPin;
  unsigned long _millisToRestart;
  Logger& _logger;
};
