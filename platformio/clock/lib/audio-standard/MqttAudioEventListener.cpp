#include <ArduinoJson.h>
#include <stdio.h>

#include "MqttAudioEventListener.h"

MqttAudioEventListener::MqttAudioEventListener(MqttModule& mqtt, AudioStatusCollector& audioStatusCollector)
    : _mqttModule(mqtt), _audioStatusCollector(audioStatusCollector) {}

void MqttAudioEventListener::onPlayStateChanged(const char* playState) {
  sendStatusUpdate();
}

void MqttAudioEventListener::onDownloadStateChanged(const char* downloadState) {
  sendStatusUpdate();
}

void MqttAudioEventListener::onVolumeChanged(uint8_t volume) {
  sendStatusUpdate();
}

void MqttAudioEventListener::sendStatusUpdate() {
  JsonDocument doc;

  _audioStatusCollector.getStatus(doc);

  char statusPayload[256];
  serializeJson(doc, statusPayload);
  _mqttModule.sendMqttMessageSilent("status", statusPayload);
}
