#pragma once

#include "log/Logger.h"
#include <Arduino.h>

class EspSerialLogger : public Logger {
public:
  void log(const char* message) override {
    Serial.print(message);
  }

  void println(const char* str = "") override {
    Serial.println(str);
  }
};
