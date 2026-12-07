#pragma once

#include "log/Logger.h"
#include <Arduino.h>

class EspSerialLogger : public Logger {
public:
  void log(LogLevel level, const char* message) override {
    // One write per message: Serial locks each write, so lines from different tasks are not mixed
    char line[MAX_MESSAGE_SIZE + 4];
    int length = snprintf(line, sizeof(line), "[%c] %s", getLevelChar(level), message);
    if (length <= 0) {
      return;
    }
    size_t lengthToWrite = (static_cast<size_t>(length) < sizeof(line)) ? static_cast<size_t>(length) : sizeof(line) - 1;
    Serial.write(reinterpret_cast<const uint8_t*>(line), lengthToWrite);
  }
};
