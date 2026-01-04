#pragma once

#include "SevenSegmentExtended.h"
#include <stdint.h>
#include <SevenSegmentTM1637.h>

#include "ClockEventListener.h"
#include "ClockConfig.h"

class ClockModule {
public:
  ClockModule(const ClockConfig& config);
  void setup();
  void loadInitialState();
  void loop();
  void setEventListener(ClockEventListener* listener) {
    _eventListener = listener;
  }
  void setServerTime(unsigned long timestamp);
  void setServerTimeZone(unsigned long timeZone);
  void setBrightness(uint8_t brightness);
  unsigned long getUnixTimestamp() const {
    return _unixTimestamp;
  }
  unsigned long getTimeZone() const {
    return _timeZoneOffsetFromServer;
  }
  uint8_t getBrightness() const {
    return _brightness;
  }

private:
  ClockConfig _config;
  ClockEventListener* _eventListener = nullptr; 
  unsigned long _lastDisplayLoop = 0;
  unsigned long _lastInitialLoadLoop = 0;

  unsigned long _unixTimestamp = 0;
  int _hour = 0;
  int _minute = 0;
  int _second = 0;
  uint8_t _prevHour = 255;
  uint8_t _prevMinute = 255;
  uint8_t _prevSecond = 255;

  unsigned long _lastTimeUpdateFromServer = 0;
  unsigned long _unixTimestampFromServer = 0;
  int _hourFromServer = 0;
  int _minuteFromServer = 0;
  int _secondFromServer = 0;
  int _timeZoneOffsetFromServer = 0;

  uint8_t _brightness = 50; // percentage
  bool _brightnessChanged = false;

  // SevenSegmentTM1637 _display;
  SevenSegmentExtended _display;

  void updateText(unsigned long now);
  void updateBrightness();
};
