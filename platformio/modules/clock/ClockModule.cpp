#include "ClockModule.h"

#include <time.h>

ClockModule::ClockModule(const ClockConfig& config, Logger& logger)
    : _config(config), _logger(logger), _display(config.clkPin, config.dioPin) {}

void ClockModule::setup() {
  _display.begin();
  _preferences.begin("clock", false);
  _brightness = _preferences.getUInt("brightness", 30U);
  _logger.info("Setting initial brightness: %d\n", _brightness);
  _display.setBacklight(_brightness);
}

void ClockModule::loop() {
  unsigned long now = millis();
  if (now - _lastDisplayLoop > _config.loopInterval) {
    updateDisplayText();
    updateBrightness();
    _lastDisplayLoop = now;
  }
}

void ClockModule::updateDisplayText() {
  bool changed = false;
  if (_text[0] != '\0') {
    if (strcmp(_text, _lastPrinted) != 0) {
      strncpy(_lastPrinted, _text, sizeof(_lastPrinted) - 1);
      _lastPrinted[sizeof(_lastPrinted) - 1] = '\0';

      _display.print(_text);
      changed = true;
    }
  } else {
    struct tm localTime;
    if (getLocalTime(&localTime, 0)) {

      char timeBuf[TEXT_LEN];
      snprintf(timeBuf, TEXT_LEN, "%02d%02d", localTime.tm_hour, localTime.tm_min);

      if (strcmp(timeBuf, _lastPrinted) != 0) {
        _display.printTime(localTime.tm_hour, localTime.tm_min, false);
        changed = true;
        strncpy(_lastPrinted, timeBuf, TEXT_LEN - 1);
        _lastPrinted[TEXT_LEN - 1] = '\0';
      }
    }
  }

  if (changed) {
    if (_eventListener) {
      _eventListener->onDisplayChanged();
    }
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
  _logger.info("Setting brightness to %d\n", _brightness);
}

void ClockModule::setText(const char* text, bool print) {
  _logger.info("Set text to: %s\n", text);
  strncpy(_text, text, sizeof(_text) - 1);
  _text[sizeof(_text) - 1] = '\0';
  if (print) {
    updateDisplayText();
  }
}
