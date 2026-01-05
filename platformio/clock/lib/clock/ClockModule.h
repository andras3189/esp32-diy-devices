#pragma once

#include "SevenSegmentExtended.h"
#include <stdint.h>
#include <SevenSegmentTM1637.h>
#include <Preferences.h>

#include "ClockEventListener.h"
#include "ClockConfig.h"

class ClockModule {
public:
  ClockModule(const ClockConfig& config);
  void setup();
  void loop();
  void setEventListener(ClockEventListener* listener) {
    _eventListener = listener;
  }
  void setBrightness(uint8_t brightness);
  unsigned long getUnixTimestamp() const {
    return _unixTimestamp;
  }
  unsigned long getTimeZone() const {
    return _timeZone;
  }
  uint8_t getBrightness() const {
    return _brightness;
  }

private:
  ClockConfig _config;
  ClockEventListener* _eventListener = nullptr; 
  Preferences _preferences;
  unsigned long _lastDisplayLoop = 0;

  unsigned long _unixTimestamp = 0;
  int _timeZone = 0;
  int _hour = 255;
  int _minute = 255;
  int _second = 255;

  uint8_t _brightness = 50; // percentage
  bool _brightnessChanged = false;

  // SevenSegmentTM1637 _display;
  SevenSegmentExtended _display;

  void updateText(unsigned long now);
  void updateBrightness();
};
