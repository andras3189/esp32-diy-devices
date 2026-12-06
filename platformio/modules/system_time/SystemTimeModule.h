#pragma once

#include <stdint.h>

#include "SystemTimeConfig.h"
#include "log/Logger.h"
#include "preferences/PreferencesStorage.h"
#include "time/TimeProvider.h"

// System time handling: time zone and the built-in (ESP-IDF) SNTP client maintaining the system time
// (display, TLS, status reports). High precision sync for multi-device scheduling is HighPrecisionTimeModule.
class SystemTimeModule {
public:
  static constexpr unsigned long BUILTIN_CHECK_INTERVAL_MS = 200;

  SystemTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger);
  virtual ~SystemTimeModule() = default;

  void setup(bool isAPMode);

  void loop(bool isAPMode);

  bool isTimeValid() const;

  uint64_t now();

  int getTimeZoneOffset() const;

  bool hasLastSuccessSync() const;
  int64_t getLastSuccessSyncUs() const;
  bool getNextSyncInMs(unsigned long& outMs) const;

protected:
  virtual void startBuiltinNtp(
      uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) = 0;
  // Protects the sync status written by the SNTP callback (another task). Only copies happen inside.
  virtual void lockState() const {}
  virtual void unlockState() const {}

  void notifyBuiltinSync(int64_t syncTimeUs);

private:
  PreferencesStorage& _preferences;
  TimeProvider& _timeProvider;
  Logger& _logger;
  SystemTimeConfig _config;

  bool _isSyncEnabled = false;
  bool _hasValidTime = false;
  unsigned long _lastBuiltinCheckMs = 0;

  // Shared state, guarded by lockState() / unlockState()
  bool _hasLastSuccessSync = false;
  int64_t _lastSuccessSyncUs = 0;
  unsigned long _lastSuccessSyncMillis = 0;

  void loadFromPreferences();
  void setupBuiltinSync();
  void loopBuiltinSync();
};
