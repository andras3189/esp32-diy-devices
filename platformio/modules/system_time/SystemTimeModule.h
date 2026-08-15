#pragma once

#include <Preferences.h>

#include "SystemTimeConfig.h"
#include "WifiModule.h"

class SystemTimeModule {
public:
  SystemTimeModule();

  bool setup(WifiModule& wifiModule);

  bool isTimeValid() const;

  time_t now() const;

  int getTimeZoneOffset() const;

private:
  SystemTimeConfig _config;
  Preferences _preferences;
  int _timeZone = 0;

  void loadFromPreferences();
};
