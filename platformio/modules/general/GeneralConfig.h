#pragma once

#include <stdint.h>

struct GeneralConfig {
  unsigned long telemetrySendFrequency = 120000;
  uint64_t slowLoopThresholdUs = 5000;
};
