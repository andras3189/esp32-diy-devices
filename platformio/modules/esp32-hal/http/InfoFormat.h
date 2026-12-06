#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

namespace InfoFormat {

inline double normalizeZeroMs(double valueMs) {
  return (valueMs > -0.005 && valueMs < 0.005) ? 0.0 : valueMs;
}

inline void formatLocalTime(char* out, size_t outSize, int64_t unixUs) {
  time_t sec = static_cast<time_t>(unixUs / 1000000LL);
  struct tm timeinfo;
  localtime_r(&sec, &timeinfo);
  strftime(out, outSize, "%Y-%m-%d %H:%M:%S", &timeinfo);
}

inline void formatCountdown(char* out, size_t outSize, unsigned long remainingMs) {
  unsigned long totalSec = (remainingMs + 999UL) / 1000UL;
  unsigned long hours = totalSec / 3600UL;
  unsigned long mins = (totalSec % 3600UL) / 60UL;
  unsigned long secs = totalSec % 60UL;

  if (hours > 0) {
    snprintf(out, outSize, "%luh %02lum %02lus", hours, mins, secs);
  } else if (mins > 0) {
    snprintf(out, outSize, "%lum %02lus", mins, secs);
  } else {
    snprintf(out, outSize, "%lus", secs);
  }
}

} // namespace InfoFormat
