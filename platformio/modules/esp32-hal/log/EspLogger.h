#pragma once

#include "log/LogBuffer.h"
#include "log/LogLevelSetting.h"
#include "log/Logger.h"
#include <Arduino.h>
#include <esp_timer.h>

// Writes every level to Serial, and the levels up to the set one into the LogBuffer (shown on the web page)
class EspLogger : public Logger {
public:
  EspLogger(LogBuffer& buffer, const LogLevelSetting& bufferLevel) : _buffer(buffer), _bufferLevel(bufferLevel) {}

  void log(LogLevel level, const char* message) override {
    writeToSerial(level, message);
    // ERROR < WARN < INFO < DEBUG
    if (level <= _bufferLevel.get()) {
      // 64 bit microseconds since boot: does not wrap around, unlike millis()
      uint64_t uptimeMs = static_cast<uint64_t>(esp_timer_get_time() / 1000);
      _buffer.append(level, uptimeMs, message);
    }
  }

private:
  static void writeToSerial(LogLevel level, const char* message) {
    // One write per message: Serial locks each write, so lines from different tasks are not mixed
    // "[L] " + message + "\n" + null terminator
    char line[4 + MAX_MESSAGE_SIZE + 1];
    int length = snprintf(line, sizeof(line) - 1, "[%c] %s", getLevelChar(level), message);
    if (length <= 0) {
      return;
    }
    // Room is kept for the "\n" even if the message was truncated
    size_t lengthToWrite = (static_cast<size_t>(length) < sizeof(line) - 1) ? static_cast<size_t>(length) : sizeof(line) - 2;
    line[lengthToWrite++] = '\n';
    Serial.write(reinterpret_cast<const uint8_t*>(line), lengthToWrite);
  }

  LogBuffer& _buffer;
  const LogLevelSetting& _bufferLevel;
};
