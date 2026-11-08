#pragma once

#include "gpio/AdcReader.h"
#include <Arduino.h>

class EspAdcReader : public AdcReader {
public:
  uint16_t read(int pin) override {
    return analogRead(pin);
  }
};
