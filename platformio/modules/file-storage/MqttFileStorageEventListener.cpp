#include "MqttFileStorageEventListener.h"

MqttFileStorageEventListener::MqttFileStorageEventListener(MqttPublisher& mqttPublisher, FileStorageStatusCollector& statusCollector)
    : _mqttPublisher(mqttPublisher), _statusCollector(statusCollector) {}

void MqttFileStorageEventListener::onFileStorageStateChanged() {
  _pendingStatusUpdate = true;
}

void MqttFileStorageEventListener::onUploadRemainingChanged() {
  _pendingStatusUpdate = true;
}

void MqttFileStorageEventListener::loop() {
  if (_pendingStatusUpdate) {
    _pendingStatusUpdate = false;
    sendStatusUpdate();
  }
}

void MqttFileStorageEventListener::sendStatusUpdate() {
  JsonDocument doc;
  _statusCollector.getStatus(doc);

  char buf[1024];
  serializeJson(doc, buf);
  _mqttPublisher.sendMqttMessageSilent("status/fs", buf);
}
