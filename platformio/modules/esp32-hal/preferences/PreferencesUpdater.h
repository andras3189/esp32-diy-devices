#pragma once

#include <Preferences.h>
#include <stdint.h>

class PreferencesUpdater {
public:
  static bool putStringBytesIfChanged(Preferences& prefs, const char* key, const char* newVal);
  static bool putIntIfChanged(Preferences& prefs, const char* key, int32_t newVal);
  static bool putUIntIfChanged(Preferences& prefs, const char* key, uint32_t newVal);
  static bool putUCharIfChanged(Preferences& prefs, const char* key, uint8_t newVal);
  static bool putBoolIfChanged(Preferences& prefs, const char* key, bool newVal);
  static bool removeIfExists(Preferences& prefs, const char* key);
};
