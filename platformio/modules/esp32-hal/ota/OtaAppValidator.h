#pragma once

#include <stdint.h>

#include "log/Logger.h"

// OTA rollback: a firmware installed by OTA boots in the "pending verify" state. If the device restarts before the
// firmware is marked valid (crash, watchdog, power loss or a planned restart), the bootloader boots the previous
// firmware again. The application has to override the weak Arduino hook, otherwise every new firmware is marked
// valid right at boot:
//   extern "C" bool verifyRollbackLater() { return true; }
// Firmware flashed over serial has no OTA state, nothing happens then.

// Marks the running firmware valid if it is still pending verification. Call it before every planned restart:
// a pending firmware must not be rolled back by its own planned restart, and a restart requested through the
// settings page or MQTT proves that the device is reachable. Returns false if marking failed.
bool markRunningAppValid(Logger& logger);

class OtaAppValidator {
public:
  static constexpr uint32_t DEFAULT_HEALTHY_UPTIME_MS = 60000;

  explicit OtaAppValidator(Logger& logger, uint32_t healthyUptimeMs = DEFAULT_HEALTHY_UPTIME_MS)
      : _logger(logger), _healthyUptimeMs(healthyUptimeMs) {}

  // Reads and logs the state of the running firmware
  void setup();
  // Marks the firmware valid once the healthy uptime has passed and isHealthy is true
  void loop(bool isHealthy);

  bool isPendingVerify() const {
    return _pendingVerify;
  }

private:
  Logger& _logger;
  const uint32_t _healthyUptimeMs;
  bool _pendingVerify = false;
};
