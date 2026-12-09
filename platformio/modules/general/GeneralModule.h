#pragma once

#include <Arduino.h>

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

private:
  GeneralConfig _config;
  Logger& _logger;
  GeneralEventListener* _eventListener = nullptr;

  unsigned long _lastTelemetrySendMillis = 0;
  bool _initialStatusSent = false;
};
