#include <ArduinoJson.h>
#include <stdio.h>

#include "MqttAudioEventListener.h"

MqttAudioEventListener::MqttAudioEventListener(MqttModule& mqtt, AudioStatusCollector& audioStatusCollector)
    : _mqttModule(mqtt), _audioStatusCollector(audioStatusCollector) {}

void MqttAudioEventListener::loop() {
  if (sendStatusUpdateScheduled && nextStatusUpdateMillis < millis()) {
    sendStatusUpdateScheduled = false;
    sendStatusUpdate();
  }
}
void MqttAudioEventListener::onPlayStateChanged(const char* playState) {
  scheduleSendStatusUpdate();
}

void MqttAudioEventListener::onDownloadStateChanged(const char* downloadState) {
  scheduleSendStatusUpdate();
}

void MqttAudioEventListener::onVolumeChanged(uint8_t volume, int sinkIndex) {
  scheduleSendStatusUpdate();
}

void MqttAudioEventListener::scheduleSendStatusUpdate() {
  nextStatusUpdateMillis = millis() + statusUpdateDebounceMs;
  sendStatusUpdateScheduled = true;
}

void MqttAudioEventListener::sendStatusUpdate() {
  JsonDocument doc;

  _audioStatusCollector.getStatus(doc);

  char statusPayload[256];
  serializeJson(doc, statusPayload);
  _mqttModule.sendMqttMessageSilent("status", statusPayload);
}
