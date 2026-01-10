#pragma once

#include <stdint.h>

struct Sht40Config {
  int sdaPin;
  int sclPin;
  unsigned long loopInterval;
  bool printToSerial;
};
