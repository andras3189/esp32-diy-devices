#pragma once

#include "RgbLedEventListener.h"
#include "RgbLedStatusCollector.h"
#include "MqttModule.h"

class MqttRgbLedEventListener : public RgbLedEventListener {

public:
  explicit MqttRgbLedEventListener(MqttModule& mqtt, RgbLedStatusCollector& statusCollector);

  void onOfflineBrightnessChanged(uint8_t offlineBrightness) override;
  void onColorChanged(uint8_t n, uint8_t r, uint8_t g, uint8_t b) override;

  void loop();

private:
  MqttModule& _mqttModule;
  RgbLedStatusCollector& _statusCollector;
  unsigned long lastStatusUpdateScheduleMillis = 0;
  bool sendStatusUpdateScheduled = false;
  unsigned long statusUpdateDebounceMs = 500;
  void scheduleSendStatusUpdate();
  void sendStatusUpdate();
};
