#include "ClockModule.h"

ClockModule::ClockModule(const ClockConfig& config) : _display(config.clkPin, config.dioPin), _config(config) {
}

void ClockModule::setup() {
  _display.begin();
  _display.setBacklight(_brightness);
  _display.print("----");
}

void ClockModule::loadInitialState() {
  if (_eventListener) {
    _eventListener->onLoadInitialState();
  }
}

void ClockModule::loop() {
  unsigned long now = millis();
  if (now - _lastInitialLoadLoop > _config.initialLoadLoopInterval) {
    if (_unixTimestampFromServer == 0) {
      loadInitialState();
    }

    _lastInitialLoadLoop = now;
  }
  if (now - _lastDisplayLoop > _config.loopInterval) {
    updateText(now);
    updateBrightness();
    _lastDisplayLoop = now;
  }
}

void ClockModule::updateText(unsigned long now) {
  unsigned long elapsedMs = now - _lastTimeUpdateFromServer;

  unsigned long elapsedSec = elapsedMs / 1000;

  unsigned long totalSeconds = _hourFromServer * 3600UL + _minuteFromServer * 60UL + _secondFromServer + elapsedSec + _timeZoneOffsetFromServer;

  // TODO check if needs seconds or millis
  _unixTimestamp = _unixTimestampFromServer + elapsedSec;
  _hour = (totalSeconds / 3600) % 24;
  _minute = (totalSeconds / 60) % 60;
  _second = totalSeconds % 60;
  if (_prevHour != _hour || _prevMinute != _minute) {
    _display.printTime(_hour, _minute, false);
    _prevHour = _hour;
    _prevMinute = _minute;
    if (_eventListener) {
      _eventListener->onDisplayChanged();
    }
  }

  // if (_prevMinute != _minute || _prevSecond != _second) {
  //   _display.printTime(_minute, _second, false);
  //   _prevMinute = _minute;
  //   _prevSecond = _second;
  //   if (_eventListener) {
  //     _eventListener->onDisplayChanged();
  //   }
  // }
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

void ClockModule::setServerTime(unsigned long timestamp) {
  // TODO check if server should send millis or seconds and divide by 1000 if millis
  _unixTimestampFromServer = timestamp;
  _hourFromServer = (timestamp / 3600) % 24;
  _minuteFromServer = (timestamp / 60) % 60;
  _secondFromServer = (timestamp) % 60;
  _lastTimeUpdateFromServer = millis();
  Serial.printf("Received time from server %d:%d:%d\n", _hourFromServer, _minuteFromServer, _secondFromServer);
}

void ClockModule::setServerTimeZone(unsigned long timeZone) {
  // TODO check if server should send millis or seconds and divide by 1000 if millis
  _timeZoneOffsetFromServer = timeZone;
  Serial.printf("Received timezone offset from server %d\n", _timeZoneOffsetFromServer);
}

void ClockModule::setBrightness(uint8_t brightness) {
  _brightness = brightness;
  _brightnessChanged = true;
  Serial.printf("Received brightness from server %d\n", _brightness);
}
