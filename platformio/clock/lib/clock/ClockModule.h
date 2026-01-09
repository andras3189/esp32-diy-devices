#pragma once

#include "SevenSegmentExtended.h"
#include <Preferences.h>
#include <SevenSegmentTM1637.h>
#include <stdint.h>

#include "ClockConfig.h"
#include "ClockEventListener.h"

class ClockModule {
public:
  ClockModule(const ClockConfig& config);
  void setup();
  void loop();
  void setEventListener(ClockEventListener* listener) {
    _eventListener = listener;
  }
  void setBrightness(uint8_t brightness);
  void setText(const char* text, bool print = false);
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

  static constexpr size_t TEXT_LEN = 5;
  char _text[TEXT_LEN] = {0};
  char _lastPrinted[TEXT_LEN] = {0};

  uint8_t _brightness = 50; // percentage
  bool _brightnessChanged = false;

  // SevenSegmentTM1637 _display;
  SevenSegmentExtended _display;

  void updateDisplayText();
  void updateBrightness();
};
