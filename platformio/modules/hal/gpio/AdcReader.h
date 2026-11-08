#pragma once

#include <stdint.h>

class AdcReader {
public:
  virtual ~AdcReader() = default;
  virtual uint16_t read(int pin) = 0;
};
