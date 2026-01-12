#pragma once

#include <stdint.h>

struct PhotoresistorConfig {
  int inputPin;
  unsigned long loopInterval;
  unsigned long minDebounceMs;
  unsigned long maxDebounceMs;
  uint16_t changeThreshold;
  unsigned long eventListenerCallDebounceMs;
  bool printToSerial;
};
