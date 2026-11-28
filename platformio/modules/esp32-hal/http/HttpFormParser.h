#pragma once

#include <stddef.h>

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

  size_t parse(char* body);
  bool hasArg(const char* key) const;
  const char* getArg(const char* key) const;

  static void urlDecodeInPlace(char* str);

private:
  FormField _fields[MAX_FORM_FIELDS];
  size_t _count = 0;

  static int hexDigitToInt(char c);
};
