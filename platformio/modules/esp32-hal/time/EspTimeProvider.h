#pragma once

#include "time/TimeProvider.h"
#include <Arduino.h>
#include <esp_timer.h>
#include <sys/time.h>

class EspTimeProvider : public TimeProvider {
public:
  unsigned long millis() override {
    return ::millis();
  }

  uint64_t getCurrentMs() override {
    return static_cast<uint64_t>(getCurrentUs() / 1000LL);
  }

  int64_t getCurrentUs() override {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return static_cast<int64_t>(tv.tv_sec) * 1000000LL + tv.tv_usec;
  }

  int64_t monotonicUs() override {
    return esp_timer_get_time();
  }

  void setCurrentUs(int64_t unixUs) override {
    int64_t sec = unixUs / 1000000LL;
    int64_t usec = unixUs % 1000000LL;
    if (usec < 0) {
      sec -= 1;
      usec += 1000000LL;
    }
    struct timeval tv;
    tv.tv_sec = static_cast<time_t>(sec);
    tv.tv_usec = static_cast<suseconds_t>(usec);
    settimeofday(&tv, nullptr);
  }

  void delay(uint32_t ms) override {
    ::delay(ms);
  }
};
