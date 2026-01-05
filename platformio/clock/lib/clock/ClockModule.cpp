#include "ClockModule.h"

#include <time.h>

ClockModule::ClockModule(const ClockConfig& config) : _display(config.clkPin, config.dioPin), _config(config) {
}

void ClockModule::setup() {
  configTime(0, 0, _config.ntpServer);
  setenv("TZ", _config.timeZone, 1);
  tzset();
  _display.begin();

  _preferences.begin("clock", false);
  _brightness = _preferences.getUInt("brightness", 30U);
  Serial.printf("Setting initial brightness: %d\n", _brightness);
  _display.setBacklight(_brightness);
  _display.print("----");
}

void ClockModule::loop() {
  unsigned long now = millis();
  if (now - _lastDisplayLoop > _config.loopInterval) {
    updateText(now);
    updateBrightness();
    _lastDisplayLoop = now;
  }
}

void ClockModule::updateText(unsigned long now) {
  struct tm localTime;
  if (getLocalTime(&localTime)) {
    _unixTimestamp = time(NULL);
    _timeZone = localTime.tm_isdst == 1 ? 7200 : 3600;
    if (localTime.tm_hour != _hour || localTime.tm_min != _minute) {
      _hour = localTime.tm_hour;
      _minute = localTime.tm_min;
      _display.printTime(_hour, _minute, false);
      if (_eventListener) {
        _eventListener->onDisplayChanged();
      }
    }

    // if (localTime.tm_sec != _second || localTime.tm_min != _minute) {
    //   _second = localTime.tm_sec;
    //   _minute = localTime.tm_min;
    //   _display.printTime(localTime.tm_min, localTime.tm_sec, false);
    //   if (_eventListener) {
    //     _eventListener->onDisplayChanged();
    //   }
    // }
  }
}

void ClockModule::updateBrightness() {
  if (_brightnessChanged) {
    _display.setBacklight(_brightness);
    if (_eventListener) {
      _eventListener->onBrightnessChanged(_brightness);
    }
    _brightnessChanged = false;
  }
}

void ClockModule::setBrightness(uint8_t brightness) {
  _brightness = brightness;
  _preferences.putUInt("brightness", _brightness);
  _brightnessChanged = true;
  Serial.printf("Setting brightness to %d\n", _brightness);
}
