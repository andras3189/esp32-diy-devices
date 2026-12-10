#pragma once

#include <Preferences.h>

#include "preferences/PreferencesStorage.h"

// One instance per user (module): Preferences keeps the open namespace in the object, so tasks sharing an instance
// could close it under each other. Separate instances are safe, NVS locks itself.
class EspPreferencesStorage : public PreferencesStorage {
public:
  bool begin(const char* name, bool readOnly = false) override {
    return _preferences.begin(name, readOnly);
  }

  void end() override {
    _preferences.end();
  }

  uint8_t getUChar(const char* key, uint8_t defaultValue = 0) override {
    return _preferences.getUChar(key, defaultValue);
  }

  size_t putUChar(const char* key, uint8_t value) override {
    return _preferences.putUChar(key, value);
  }

  uint32_t getUInt(const char* key, uint32_t defaultValue = 0) override {
    return _preferences.getUInt(key, defaultValue);
  }

  size_t putUInt(const char* key, uint32_t value) override {
    return _preferences.putUInt(key, value);
  }

  size_t getBytes(const char* key, void* buf, size_t maxLen) override {
    return _preferences.getBytes(key, buf, maxLen);
  }

private:
  Preferences _preferences;
};
