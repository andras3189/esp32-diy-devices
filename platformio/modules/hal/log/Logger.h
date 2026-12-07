#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>

enum class LogLevel : uint8_t {
  ERROR,
  WARN,
  INFO,
  DEBUG
};

class Logger {
public:
  // Longest formatted message (with the terminating null), longer ones are truncated
  static constexpr size_t MAX_MESSAGE_SIZE = 256;

  virtual ~Logger() = default;

  // Writes one already formatted message. The implementation decides where it goes and how the level is shown.
  virtual void log(LogLevel level, const char* message) = 0;

  void error(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::ERROR, format, args);
    va_end(args);
  }

  void warn(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::WARN, format, args);
    va_end(args);
  }

  void info(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::INFO, format, args);
    va_end(args);
  }

  void debug(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::DEBUG, format, args);
    va_end(args);
  }

  // Same as info(), kept for the existing callers
  void printf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::INFO, format, args);
    va_end(args);
  }

  // Logs str with a new line on info level, kept for the existing callers
  void println(const char* str = "") {
    info("%s\n", str);
  }

  static char getLevelChar(LogLevel level) {
    switch (level) {
    case LogLevel::ERROR:
      return 'E';
    case LogLevel::WARN:
      return 'W';
    case LogLevel::INFO:
      return 'I';
    case LogLevel::DEBUG:
      return 'D';
    default:
      return '?';
    }
  }

private:
  void logFormatted(LogLevel level, const char* format, va_list args) {
    char buffer[MAX_MESSAGE_SIZE];
    vsnprintf(buffer, sizeof(buffer), format, args);
    log(level, buffer);
  }
};
