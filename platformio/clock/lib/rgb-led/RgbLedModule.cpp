#include "RgbLedModule.h"

static inline int constrict(int value, int min, int max) {
  if (value < min) {
    return min;
  }
  if (value > max) {
    return max;
  }
  return value;
}

RgbLedModule::RgbLedModule(uint16_t n, int16_t pin, const char* name) : _pixels(n, pin), _name(name) {
}

void RgbLedModule::setup() {
  _preferences.begin(_name, false);

  _offlineBrightness = _preferences.getUInt("brightness", 30U);

  _pixels.begin();
  _pixels.setBrightness(255U);
  _pixels.clear();
  _pixels.show();
}

void RgbLedModule::loop() {
}

void RgbLedModule::setOfflineBrightness(uint8_t offlineBrightness) {
  if (_offlineBrightness == offlineBrightness) {
    return;
  }
  _offlineBrightness = offlineBrightness;

  _preferences.putUInt("brightness", offlineBrightness);
  if (_eventListener) {
    _eventListener->onOfflineBrightnessChanged(offlineBrightness);
  }
}

void RgbLedModule::setColor(uint8_t n, uint8_t r, uint8_t g, uint8_t b) {
  _pixels.setPixelColor(n, _pixels.Color(r, g, b));
  _pixels.show();
  if (_eventListener) {
    _eventListener->onColorChanged(n, r, g, b);
  }
}

void RgbLedModule::setOfflineColor(uint8_t n, uint8_t r_target, uint8_t g_target, uint8_t b_target) {
  if (_offlineBrightness <= 0) {
    return;
  }

  float factor = _offlineBrightness / 255.0;

  float r_weight = 1.0;
  float g_weight = 0.4;
  float b_weight = 1.3;

  int r = constrict((int)(r_target * factor * r_weight), 0, 255);
  int g = constrict((int)(g_target * factor * g_weight), 0, 255);
  int b = constrict((int)(b_target * factor * b_weight), 0, 255);

  _pixels.setPixelColor(n, r, g, b);
  _pixels.show();
}

uint8_t RgbLedModule::getOfflineBrightness() const {
  return _offlineBrightness;
}
uint32_t RgbLedModule::getColor(uint8_t n) const {
  return _pixels.getPixelColor(n);
}
