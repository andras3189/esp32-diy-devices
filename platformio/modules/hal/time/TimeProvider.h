#pragma once

#include <stdint.h>

class TimeProvider {
public:
  virtual ~TimeProvider() = default;
  virtual unsigned long millis() = 0;
  virtual uint64_t getCurrentMs() {
    return static_cast<uint64_t>(millis());
  }
  virtual int64_t getCurrentUs() {
    return static_cast<int64_t>(getCurrentMs()) * 1000LL;
  }
  // Monotonic time since boot in microseconds. Never jumps, unaffected by setCurrentUs() or SNTP.
  virtual int64_t monotonicUs() {
    return static_cast<int64_t>(millis()) * 1000LL;
  }
  virtual void setCurrentUs(int64_t unixUs) {
    (void)unixUs;
  }
  virtual void delay(uint32_t ms) {}
};
