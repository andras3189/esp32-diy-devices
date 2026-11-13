#pragma once

#include <Preferences.h>

#include "preferences/PreferencesStorage.h"

class EspPreferencesStorage : public PreferencesStorage {
public:
  bool begin(const char* name, bool readOnly = false) override {
    return _preferences.begin(name, readOnly);
  }

  void end() override {
    _preferences.end();
  }

  uint32_t getUInt(const char* key, uint32_t defaultValue = 0) override {
    return _preferences.getUInt(key, defaultValue);
  }

  size_t putUInt(const char* key, uint32_t value) override {
    return _preferences.putUInt(key, value);
  }

private:
  Preferences _preferences;
};
