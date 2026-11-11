#pragma once

#include <stdint.h>

struct I2SAudioOutputConfig {
  uint8_t doutPin;
  uint8_t bclkPin;
  uint8_t lrcPin;
  uint8_t sdPin;
};
