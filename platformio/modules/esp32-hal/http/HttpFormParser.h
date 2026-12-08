#pragma once

#include <stddef.h>

#include "log/Logger.h"

#ifndef HTTP_MAX_FORM_FIELDS
#define HTTP_MAX_FORM_FIELDS 64
#endif

class HttpFormParser {
public:
  static constexpr size_t MAX_FORM_FIELDS = HTTP_MAX_FORM_FIELDS;

  struct FormField {
    const char* key;
    const char* value;
  };

  explicit HttpFormParser(Logger& logger) : _logger(logger) {}

  size_t parse(char* body);
  bool hasArg(const char* key) const;
  const char* getArg(const char* key) const;

  static void urlDecodeInPlace(char* str);

private:
  Logger& _logger;
  FormField _fields[MAX_FORM_FIELDS];
  size_t _count = 0;

  static int hexDigitToInt(char c);
};
