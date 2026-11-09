#pragma once

#include "AudioEventListener.h"
#include "AudioStatusCollector.h"
#include "mqtt/MqttPublisher.h"

class MqttAudioEventListener : public AudioEventListener {

public:
  explicit MqttAudioEventListener(MqttPublisher& mqttPublisher, AudioStatusCollector& audioStatusCollector);
  void onPlayStateChanged(const char* playState) override;
  void onDownloadStateChanged(const char* downloadState) override;
  void onVolumeChanged(uint8_t volume, int sinkIndex) override;
  void loop();

private:
  MqttPublisher& _mqttPublisher;
  AudioStatusCollector& _audioStatusCollector;
  unsigned long nextStatusUpdateMillis = 0;
  bool sendStatusUpdateScheduled = false;
  unsigned long statusUpdateDebounceMs = 500;
  void scheduleSendStatusUpdate();
  void sendStatusUpdate();
};
