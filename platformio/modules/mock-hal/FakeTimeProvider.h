#pragma once

#include "time/TimeProvider.h"

class FakeTimeProvider : public TimeProvider {
public:
  unsigned long _now = 1000;
  int64_t _subMsUs = 0;
  int64_t _wallOffsetUs = 0;

  unsigned long millis() override {
    return _now;
  }

  uint64_t getCurrentMs() override {
    return static_cast<uint64_t>(getCurrentUs() / 1000LL);
  }

  int64_t getCurrentUs() override {
    return getMonotonicUs() + _wallOffsetUs;
  }

  int64_t monotonicUs() override {
    return getMonotonicUs();
  }

  void setCurrentUs(int64_t unixUs) override {
    _wallOffsetUs = unixUs - getMonotonicUs();
  }

  void delay(uint32_t ms) override {
    _now += ms;
  }

  void advanceTime(unsigned long ms) {
    _now += ms;
  }

  void advanceTimeUs(int64_t us) {
    int64_t totalSubUs = _subMsUs + us;
    if (totalSubUs >= 0) {
      _now += static_cast<unsigned long>(totalSubUs / 1000LL);
      _subMsUs = totalSubUs % 1000LL;
    }
  }

  void setTime(unsigned long ms) {
    _now = ms;
    _subMsUs = 0;
  }

private:
  int64_t getMonotonicUs() const {
    return static_cast<int64_t>(_now) * 1000LL + _subMsUs;
  }
};
