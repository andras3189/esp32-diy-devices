#pragma once

#include <stdint.h>

struct StandardAudioConfig {
  uint8_t doutPin;
  uint8_t bclkPin;
  uint8_t lrcPin;
  uint8_t sdPin;
  unsigned long volumeChangeDurationMs;
};
