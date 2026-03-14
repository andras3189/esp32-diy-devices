#include "RgbLedModule.h"

RgbLedModule::RgbLedModule(uint16_t n, int16_t pin, const char* name) : _pixels(n, pin), _name(name) {
}

void RgbLedModule::setup() {
  _preferences.begin(_name, false);

  _enabled = _preferences.getBool("enabled", true);

  _pixels.begin();
  _pixels.setBrightness(_preferences.getUInt("brigthness", 50U));
  _pixels.clear();
}

void RgbLedModule::loop() {
}

void RgbLedModule::setEnabled(bool enabled) {
  if (_enabled == enabled) {
    return;
  }

  if (!enabled) {
    clear();
  }
  _enabled = enabled;
  _preferences.putBool("enabled", _enabled);
  if (_eventListener) {
    _eventListener->onEnabledChanged(enabled);
  }
}

void RgbLedModule::setBrightness(uint8_t brightness) {
  if (_enabled) {
    _pixels.setBrightness(brightness);
    _pixels.show();

    _preferences.putUInt("brightness", brightness);
    if (_eventListener) {
      _eventListener->onBrightnessChanged(brightness);
    }
  }
}

void RgbLedModule::setColor(uint8_t n, uint8_t r, uint8_t g, uint8_t b) {
  if (_enabled) {
    _pixels.setPixelColor(n, _pixels.Color(r, g, b));
    _pixels.show();
    if (_eventListener) {
      _eventListener->onColorChanged(n, r, g, b);
    }
  }
}

void RgbLedModule::clear() {
  if (_enabled) {
    _pixels.clear();
    _pixels.show();
    if (_eventListener) {
      _eventListener->onColorChanged(0, 0, 0, 0);
    }
  }
}

uint8_t RgbLedModule::getBrightness() const {
  return _pixels.getBrightness();
}
uint32_t RgbLedModule::getColor(uint8_t n) const {
  return _pixels.getPixelColor(n);
}
