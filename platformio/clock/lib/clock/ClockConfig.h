#pragma once

struct ClockConfig {
  int clkPin;
  int dioPin;
  unsigned long loopInterval;
  const char* timeZone;
  const char* ntpServer;
};
