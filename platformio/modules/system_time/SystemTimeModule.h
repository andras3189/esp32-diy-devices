#pragma once

#include <Preferences.h>

#include "SystemTimeConfig.h"
#include "time/TimeProvider.h"

class SystemTimeModule {
public:
  explicit SystemTimeModule(TimeProvider& timeProvider);

  void setup(bool isAPMode);

  void loop(bool isAPMode);

  bool isTimeValid() const;

  uint64_t now();

  int getTimeZoneOffset() const;

private:
  TimeProvider& _timeProvider;
  SystemTimeConfig _config;
  Preferences _preferences;
  int _timeZone = 0;

  static constexpr size_t CHECK_INTERVAL = 200; 
  unsigned long _lastCheck = 0;
  bool _hasValidTime = false;

  void loadFromPreferences();
};
