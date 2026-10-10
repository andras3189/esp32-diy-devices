#include "MqttFileStorageEventListener.h"

MqttFileStorageEventListener::MqttFileStorageEventListener(MqttModule& mqtt, FileStorageStatusCollector& statusCollector)
    : _mqttModule(mqtt), _statusCollector(statusCollector) {}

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
  _mqttModule.sendMqttMessageSilent("status/fs", buf);
}
