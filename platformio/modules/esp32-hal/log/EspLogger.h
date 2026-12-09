#pragma once

#include "log/LogBuffer.h"
#include "log/Logger.h"
#include <Arduino.h>
#include <atomic>
#include <esp_timer.h>

// Writes every level to Serial, and the levels up to the buffer level into the LogBuffer (shown on the web page)
class EspLogger : public Logger {
public:
  static constexpr LogLevel DEFAULT_BUFFER_LEVEL = LogLevel::INFO;

  explicit EspLogger(LogBuffer& buffer) : _buffer(buffer) {}

  void log(LogLevel level, const char* message) override {
    writeToSerial(level, message);
    // ERROR < WARN < INFO < DEBUG
    if (level <= _bufferLevel.load(std::memory_order_relaxed)) {
      // 64 bit microseconds since boot: does not wrap around, unlike millis()
      uint64_t uptimeMs = static_cast<uint64_t>(esp_timer_get_time() / 1000);
      _buffer.append(level, uptimeMs, message);
    }
  }

  // The most detailed level stored in the buffer; DEFAULT_BUFFER_LEVEL until the saved one is set (not saved here)
  void setBufferLevel(LogLevel level) {
    _bufferLevel.store(level, std::memory_order_relaxed);
  }

  LogLevel getBufferLevel() const {
    return _bufferLevel.load(std::memory_order_relaxed);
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
  // Read by every logging task, set from the web page: relaxed is enough, no other data depends on it
  std::atomic<LogLevel> _bufferLevel{DEFAULT_BUFFER_LEVEL};
};
