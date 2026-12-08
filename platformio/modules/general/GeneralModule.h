#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "GeneralConfig.h"
#include "GeneralEventListener.h"
#include "log/Logger.h"

class GeneralModule {
public:
  GeneralModule(const GeneralConfig& config, Logger& logger);

  void setup();
  void loop(bool isMqttConnected = true);

  void setEventListener(GeneralEventListener* listener);

  void triggerStatusUpdate();
  void triggerTelemetryUpdate();
  void restart();

  uint32_t getSlowLoopCount() const;

private:
  GeneralConfig _config;
  Logger& _logger;
  GeneralEventListener* _eventListener = nullptr;

  unsigned long _lastTelemetrySendMillis = 0;
  bool _initialStatusSent = false;

  bool _hasLastLoopMicros = false;
  int64_t _lastLoopMicros = 0;
  uint32_t _slowLoopCount = 0;
};
