#include <ArduinoJson.h>
#include <stdio.h>

#include "MqttClockEventListener.h"

MqttClockEventListener::MqttClockEventListener(MqttModule& mqtt, ClockStatusCollector& ClockStatusCollector)
    : _mqttModule(mqtt), _clockStatusCollector(ClockStatusCollector) {}

void MqttClockEventListener::onLoadInitialState() {
  _mqttModule.sendMqttMessageSilent("trigger", "load_initial_state");
}

void MqttClockEventListener::onBrightnessChanged(uint8_t brightness) {
  sendStatusUpdate();
}

void MqttClockEventListener::onDisplayChanged() {
  // sendStatusUpdate();
}

void MqttClockEventListener::sendStatusUpdate() {
  JsonDocument doc;

  _clockStatusCollector.getStatus(doc);

  char statusPayload[256];
  serializeJson(doc, statusPayload);
  _mqttModule.sendMqttMessageSilent("status", statusPayload);
}
