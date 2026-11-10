#pragma once

#include "time/TimeProvider.h"

class FakeTimeProvider : public TimeProvider {
public:
  unsigned long _now = 1000;

  unsigned long millis() override {
    return _now;
  }

  uint64_t getCurrentMs() override {
    return static_cast<uint64_t>(_now);
  }

  void delay(uint32_t ms) override {
    _now += ms;
  }

  void advanceTime(unsigned long ms) {
    _now += ms;
  }

  void setTime(unsigned long ms) {
    _now = ms;
  }
};
