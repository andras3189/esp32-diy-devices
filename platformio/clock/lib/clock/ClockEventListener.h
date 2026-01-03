#pragma once

#include <stdint.h>

class ClockEventListener {
public:
  virtual ~ClockEventListener() = default;

  virtual void onLoadInitialState() {}
  virtual void onDisplayChanged() {}
  virtual void onBrightnessChanged(uint8_t brightness) {}
};
