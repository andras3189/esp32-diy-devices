#include <ArduinoJson.h>
#include <stdio.h>

#include "MqttAudioEventListener.h"

MqttAudioEventListener::MqttAudioEventListener(MqttPublisher& mqttPublisher, AudioStatusCollector& audioStatusCollector,
                                               TimeProvider& timeProvider)
    : _mqttPublisher(mqttPublisher), _audioStatusCollector(audioStatusCollector), _timeProvider(timeProvider) {}

void MqttAudioEventListener::loop() {
  if (sendStatusUpdateScheduled &&
      _timeProvider.millis() - lastStatusUpdateScheduleMillis > statusUpdateDebounceMs) {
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
  lastStatusUpdateScheduleMillis = _timeProvider.millis();
  sendStatusUpdateScheduled = true;
}

void MqttAudioEventListener::sendStatusUpdate() {
  JsonDocument doc;

  _audioStatusCollector.getStatus(doc);

  char statusPayload[256];
  serializeJson(doc, statusPayload);
  _mqttPublisher.sendMqttMessageSilent("status", statusPayload);
}
