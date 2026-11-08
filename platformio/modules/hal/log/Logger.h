#pragma once

#include <cstdarg>
#include <cstdio>

class Logger {
public:
  virtual ~Logger() = default;

  virtual void log(const char* message) = 0;

  virtual void println(const char* str = "") {
    log(str);
    log("\n");
  }

  void printf(const char* format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    log(buffer);
  }
};
