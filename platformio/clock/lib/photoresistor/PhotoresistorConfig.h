#pragma once

#include <stdint.h>

struct PhotoresistorConfig {
  int inputPin;
  unsigned long loopInterval;
  bool printToSerial;
};
