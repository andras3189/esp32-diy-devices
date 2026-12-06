#pragma once

#include <freertos/FreeRTOS.h>
#include <sys/time.h>

#include "SystemTimeModule.h"

class Esp32SystemTimeModule : public SystemTimeModule {
public:
  Esp32SystemTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
      : SystemTimeModule(preferences, timeProvider, logger) {}
  ~Esp32SystemTimeModule() override;

protected:
  void startBuiltinNtp(
      uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) override;
  void lockState() const override;
  void unlockState() const override;

private:
  static void onBuiltinTimeSync(struct timeval* tv);

  mutable portMUX_TYPE _stateMux = portMUX_INITIALIZER_UNLOCKED;
};
