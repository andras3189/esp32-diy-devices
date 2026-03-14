#include "RgbLedStatusCollector.h"

RgbLedStatusCollector::RgbLedStatusCollector(RgbLedModule& rgbLedModule) : _rgbLedModule(rgbLedModule) {
}

void RgbLedStatusCollector::getStatus(JsonDocument& doc) {
  const char* name =_rgbLedModule.getName();
  doc[name]["enabled"] = _rgbLedModule.isEnabled();
  doc[name]["brightness"] = _rgbLedModule.getBrightness();

  uint32_t colorInt = _rgbLedModule.getColor(0);

  uint8_t r = (colorInt >> 16) & 0xFF;
  uint8_t g = (colorInt >> 8) & 0xFF;
  uint8_t b = colorInt & 0xFF;

  char colorStr[16];
  snprintf(colorStr, sizeof(colorStr), "%d,%d,%d", r, g, b);

  doc[name]["color"] = colorStr;
}
