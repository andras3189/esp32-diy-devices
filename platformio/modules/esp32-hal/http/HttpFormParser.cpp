#include "http/HttpFormParser.h"

#include <Arduino.h>
#include <string.h>

size_t HttpFormParser::parse(char* body) {
  _count = 0;
  char* cursor = body;

  while (cursor != nullptr && *cursor != '\0' && _count < MAX_FORM_FIELDS) {
    char* nextAmp = strchr(cursor, '&');
    if (nextAmp != nullptr) {
      *nextAmp = '\0';
    }

    char* eq = strchr(cursor, '=');
    if (eq != nullptr) {
      *eq = '\0';
      urlDecodeInPlace(cursor);
      urlDecodeInPlace(eq + 1);
      _fields[_count++] = {cursor, eq + 1};
    } else if (*cursor != '\0') {
      urlDecodeInPlace(cursor);
      _fields[_count++] = {cursor, ""};
    }

    cursor = (nextAmp != nullptr) ? (nextAmp + 1) : nullptr;
  }
  if (cursor != nullptr && *cursor != '\0') {
    Serial.println("HttpFormParser: MAX_FORM_FIELDS reached, form truncated!");
  }
  return _count;
}

bool HttpFormParser::hasArg(const char* key) const {
  for (size_t i = 0; i < _count; i++) {
    if (strcmp(_fields[i].key, key) == 0) {
      return true;
    }
  }
  return false;
}

const char* HttpFormParser::getArg(const char* key) const {
  for (size_t i = 0; i < _count; i++) {
    if (strcmp(_fields[i].key, key) == 0) {
      return _fields[i].value;
    }
  }
  return "";
}

void HttpFormParser::urlDecodeInPlace(char* str) {
  char* src = str;
  char* dst = str;
  while (*src != '\0') {
    if (*src == '+') {
      *dst++ = ' ';
      src++;
    } else if (*src == '%' && src[1] != '\0' && src[2] != '\0') {
      int hi = hexDigitToInt(src[1]);
      int lo = hexDigitToInt(src[2]);
      if (hi >= 0 && lo >= 0) {
        *dst++ = static_cast<char>((hi << 4) | lo);
        src += 3;
      } else {
        *dst++ = *src++;
      }
    } else {
      *dst++ = *src++;
    }
  }
  *dst = '\0';
}

int HttpFormParser::hexDigitToInt(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}
