#pragma once

#include <Arduino.h>

#include "GeneralConfig.h"
#include "GeneralEventListener.h"

class GeneralModule {
public:
  GeneralModule();
  explicit GeneralModule(const GeneralConfig& config);

  void setup();
  void loop(bool isMqttConnected = true);

  void setEventListener(GeneralEventListener* listener);

  void triggerStatusUpdate();
  void triggerTelemetryUpdate();
  void restart();

private:
  GeneralConfig _config;
  GeneralEventListener* _eventListener = nullptr;

  unsigned long _lastTelemetrySendMillis = 0;
  bool _initialStatusSent = false;
};
