#pragma once

#include <stdint.h>

class TimeProvider {
public:
  virtual ~TimeProvider() = default;
  virtual unsigned long millis() = 0;
  virtual uint64_t getCurrentMs() {
    return static_cast<uint64_t>(millis());
  }
  virtual void delay(uint32_t ms) {}
};
