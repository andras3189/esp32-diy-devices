#pragma once

#include "ClockEventListener.h"
#include "ClockStatusCollector.h"
#include "MqttModule.h"

class MqttClockEventListener : public ClockEventListener {

public:
  explicit MqttClockEventListener(MqttModule& mqtt, ClockStatusCollector& ClockStatusCollector);
  void onLoadInitialState() override;
  void onBrightnessChanged(uint8_t brightness) override;
  void onDisplayChanged() override;

private:
  MqttModule& _mqttModule;
  ClockStatusCollector& _clockStatusCollector;
  void sendStatusUpdate();
};
