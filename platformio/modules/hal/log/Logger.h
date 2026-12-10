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

  // Writes one already formatted message: one line, without a line ending (the implementation ends the line).
  // The implementation decides where it goes and how the level is shown.
  virtual void log(LogLevel level, const char* message) = 0;

  // The format is one line without "\n": the line is ended by the logger.
  // The format attribute lets the compiler check the arguments against the format (-Wformat); 1 is "this".
  __attribute__((format(printf, 2, 3))) void error(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::ERROR, format, args);
    va_end(args);
  }

  __attribute__((format(printf, 2, 3))) void warn(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::WARN, format, args);
    va_end(args);
  }

  __attribute__((format(printf, 2, 3))) void info(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::INFO, format, args);
    va_end(args);
  }

  __attribute__((format(printf, 2, 3))) void debug(const char* format, ...) {
    va_list args;
    va_start(args, format);
    logFormatted(LogLevel::DEBUG, format, args);
    va_end(args);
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

  static const char* getLevelName(LogLevel level) {
    switch (level) {
    case LogLevel::ERROR:
      return "error";
    case LogLevel::WARN:
      return "warn";
    case LogLevel::INFO:
      return "info";
    case LogLevel::DEBUG:
      return "debug";
    default:
      return "?";
    }
  }

private:
  void logFormatted(LogLevel level, const char* format, va_list args) {
    char buffer[MAX_MESSAGE_SIZE];
    int length = vsnprintf(buffer, sizeof(buffer), format, args);
    if (length < 0) {
      return;
    }
    size_t textLength = (static_cast<size_t>(length) < sizeof(buffer)) ? static_cast<size_t>(length) : sizeof(buffer) - 1;
    // A trailing line ending (e.g. from asctime()) would give an empty line, the implementation ends the line
    while (textLength > 0 && (buffer[textLength - 1] == '\n' || buffer[textLength - 1] == '\r')) {
      textLength--;
    }
    buffer[textLength] = '\0';
    log(level, buffer);
  }
};
