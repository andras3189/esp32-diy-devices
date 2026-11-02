#ifndef UNIT_TEST
#include <ArduinoJson.h>
#include <stdio.h>

#include "MqttPhotoresistorEventListener.h"

MqttPhotoresistorEventListener::MqttPhotoresistorEventListener(MqttModule& mqtt, PhotoresistorStatusCollector& statusCollector)
    : _mqtt(mqtt), _statusCollector(statusCollector) {}

void MqttPhotoresistorEventListener::onValueChanged(uint16_t value) {
  sendStatusUpdate();
}

void MqttPhotoresistorEventListener::sendStatusUpdate() {
  JsonDocument doc;

  _statusCollector.getStatus(doc);

  char statusPayload[256];
  serializeJson(doc, statusPayload);
  _mqtt.sendMqttMessageSilent("status", statusPayload);
}
#endif
