#pragma once

#include <stdint.h>

struct SystemTimeConfig {
  char ntpServer1[65] = "pool.ntp.org";
  char ntpServer2[65] = "";
  char ntpServer3[65] = "";
  char timeZone[65] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
  uint32_t syncIntervalMin = 15;
};
