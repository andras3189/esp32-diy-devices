#pragma once

#include <stddef.h>
#include <stdint.h>

class PreferencesStorage {
public:
  virtual ~PreferencesStorage() = default;

  virtual bool begin(const char* name, bool readOnly = false) = 0;
  virtual void end() = 0;
  virtual uint32_t getUInt(const char* key, uint32_t defaultValue = 0) = 0;
  virtual size_t putUInt(const char* key, uint32_t value) = 0;
};
