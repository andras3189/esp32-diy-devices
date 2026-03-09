#pragma once

#include "AudioEventListener.h"
#include "AudioStatusCollector.h"
#include "MqttModule.h"

class MqttAudioEventListener : public AudioEventListener {

public:
  explicit MqttAudioEventListener(MqttModule& mqtt, AudioStatusCollector& audioStatusCollector);
  void onPlayStateChanged(const char* playState) override;
  void onDownloadStateChanged(const char* downloadState) override;
  void onVolumeChanged(uint8_t volume, int sinkIndex) override;
  void loop();

private:
  MqttModule& _mqttModule;
  AudioStatusCollector& _audioStatusCollector;
  unsigned long nextStatusUpdateMillis = 0;
  bool sendStatusUpdateScheduled = false;
  unsigned long statusUpdateDebounceMs = 500;
  void scheduleSendStatusUpdate();
  void sendStatusUpdate();
};
