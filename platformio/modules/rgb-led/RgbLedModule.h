#pragma once

#include <Adafruit_NeoPixel.h>
#include <Preferences.h>
#include <stdint.h>

#include "RgbLedEventListener.h"

class RgbLedModule {
public:
  RgbLedModule(uint16_t n, int16_t pin, const char* name);
  void setup();
  void loop();

  void setOfflineBrightness(uint8_t offlineBrightness);
  void setColor(uint8_t n, uint8_t r, uint8_t g, uint8_t b);
  void setOfflineColor(uint8_t n, uint8_t r_target, uint8_t g_target, uint8_t b_target);

  uint8_t getOfflineBrightness() const;
  uint32_t getColor(uint8_t n) const;

  const char* getName() {
    return _name;
  }
  void setEventListener(RgbLedEventListener* listener) {
    _eventListener = listener;
  }

private:
  Preferences _preferences;
  RgbLedEventListener* _eventListener = nullptr;
  Adafruit_NeoPixel _pixels;
  uint8_t _offlineBrightness;

  const char* _name;
};
