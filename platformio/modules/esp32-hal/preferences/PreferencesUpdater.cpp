#include "preferences/PreferencesUpdater.h"

#include <string.h>

bool PreferencesUpdater::putStringBytesIfChanged(
    Preferences& prefs, const char* key, const char* newVal) {
  if (newVal == nullptr) {
    return false;
  }
  size_t newLen = strlen(newVal) + 1;
  if (prefs.isKey(key)) {
    size_t existingLen = prefs.getBytesLength(key);
    if (existingLen == newLen) {
      char buf[128];
      if (existingLen <= sizeof(buf)) {
        size_t read = prefs.getBytes(key, buf, existingLen);
        if (read == existingLen && memcmp(buf, newVal, newLen) == 0) {
          return false;
        }
      }
    }
  }
  prefs.putBytes(key, newVal, newLen);
  return true;
}

bool PreferencesUpdater::putIntIfChanged(Preferences& prefs, const char* key, int32_t newVal) {
  if (prefs.isKey(key) && prefs.getInt(key) == newVal) {
    return false;
  }
  prefs.putInt(key, newVal);
  return true;
}

bool PreferencesUpdater::putUIntIfChanged(Preferences& prefs, const char* key, uint32_t newVal) {
  if (prefs.isKey(key) && prefs.getUInt(key) == newVal) {
    return false;
  }
  prefs.putUInt(key, newVal);
  return true;
}

bool PreferencesUpdater::putUCharIfChanged(Preferences& prefs, const char* key, uint8_t newVal) {
  if (prefs.isKey(key) && prefs.getUChar(key) == newVal) {
    return false;
  }
  prefs.putUChar(key, newVal);
  return true;
}

bool PreferencesUpdater::putBoolIfChanged(Preferences& prefs, const char* key, bool newVal) {
  if (prefs.isKey(key) && prefs.getBool(key) == newVal) {
    return false;
  }
  prefs.putBool(key, newVal);
  return true;
}

bool PreferencesUpdater::removeIfExists(Preferences& prefs, const char* key) {
  if (!prefs.isKey(key)) {
    return false;
  }
  prefs.remove(key);
  return true;
}
