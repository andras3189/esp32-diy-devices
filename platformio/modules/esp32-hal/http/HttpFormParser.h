#pragma once

#include <stddef.h>

class HttpFormParser {
public:
  static constexpr size_t MAX_FORM_FIELDS = 32;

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
