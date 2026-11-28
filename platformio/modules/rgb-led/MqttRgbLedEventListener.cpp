#include <ArduinoJson.h>
#include <stdio.h>

#include "MqttRgbLedEventListener.h"

MqttRgbLedEventListener::MqttRgbLedEventListener(MqttModule& mqtt, RgbLedStatusCollector& statusCollector)
    : _mqttModule(mqtt), _statusCollector(statusCollector) {}

void MqttRgbLedEventListener::loop() {
  if (sendStatusUpdateScheduled &&
      millis() - lastStatusUpdateScheduleMillis > statusUpdateDebounceMs) {
    sendStatusUpdateScheduled = false;
    sendStatusUpdate();
  }
}

void MqttRgbLedEventListener::onOfflineBrightnessChanged(uint8_t offlineBrightness) {
  scheduleSendStatusUpdate();
}
void MqttRgbLedEventListener::onColorChanged(uint8_t n, uint8_t r, uint8_t g, uint8_t b) {
  scheduleSendStatusUpdate();
}

void MqttRgbLedEventListener::scheduleSendStatusUpdate() {
  lastStatusUpdateScheduleMillis = millis();
  sendStatusUpdateScheduled = true;
}

void MqttRgbLedEventListener::sendStatusUpdate() {
  JsonDocument doc;

  _statusCollector.getStatus(doc);

  char statusPayload[256];
  serializeJson(doc, statusPayload);
  _mqttModule.sendMqttMessageSilent("status", statusPayload);
}
