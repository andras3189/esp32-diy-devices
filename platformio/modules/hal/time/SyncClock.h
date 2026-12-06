#pragma once

#include <stdint.h>

// Shared time reference for scheduling events at a common wall-clock moment on multiple devices.
// The wall-clock time is derived as: epochUs = TimeProvider::monotonicUs() + offsetUs
class SyncClock {
public:
  virtual ~SyncClock() = default;

  // Returns false if no valid time is available yet.
  virtual bool getEpochOffsetUs(int64_t& outOffsetUs) const = 0;
};
