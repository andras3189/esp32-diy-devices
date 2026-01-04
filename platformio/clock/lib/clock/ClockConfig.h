#pragma once

struct ClockConfig {
  int clkPin;
  int dioPin;
  unsigned long loopInterval;
  unsigned long initialLoadLoopInterval;
};
