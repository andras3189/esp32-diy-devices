#pragma once

#include "time/TimeProvider.h"
#include <Arduino.h>
#include <sys/time.h>

class EspTimeProvider : public TimeProvider {
public:
  unsigned long millis() override {
    return ::millis();
  }

  uint64_t getCurrentMs() override {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return static_cast<uint64_t>(tv.tv_sec) * 1000ULL + (tv.tv_usec / 1000);
  }

  void delay(uint32_t ms) override {
    ::delay(ms);
  }
};
