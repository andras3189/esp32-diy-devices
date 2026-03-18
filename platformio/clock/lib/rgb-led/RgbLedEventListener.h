#pragma once

#include <stdint.h>

class RgbLedEventListener {
public:
  virtual ~RgbLedEventListener() = default;

  virtual void onOfflineBrightnessChanged(uint8_t offlineBrightness) {}
  virtual void onColorChanged(uint8_t n, uint8_t r, uint8_t g, uint8_t b) {}
};
