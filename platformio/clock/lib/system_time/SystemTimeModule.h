#pragma once

#include "SystemTimeConfig.h"
#include "WifiModule.h"

class SystemTimeModule {
public:
  SystemTimeModule(const SystemTimeConfig& config);

  bool setup(WifiModule& wifiModule);

  bool isTimeValid() const;

  time_t now() const;

  int getTimeZoneOffset() const;

private:
  SystemTimeConfig _config;
  int _timeZone = 0;
};
