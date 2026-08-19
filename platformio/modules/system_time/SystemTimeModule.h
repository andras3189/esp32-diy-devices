#pragma once

#include <Preferences.h>

#include "SystemTimeConfig.h"

class SystemTimeModule {
public:
  SystemTimeModule();

  void setup(bool isAPMode);

  void loop(bool isAPMode);

  bool isTimeValid() const;

  time_t now() const;

  int getTimeZoneOffset() const;

private:
  SystemTimeConfig _config;
  Preferences _preferences;
  int _timeZone = 0;

  static constexpr size_t CHECK_INTERVAL = 2500; 
  unsigned long _lastCheck = 0;
  bool _hasValidTime = false;

  void loadFromPreferences();
};
