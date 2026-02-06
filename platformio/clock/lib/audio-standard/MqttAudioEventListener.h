#pragma once

#include "AudioEventListener.h"
#include "AudioStatusCollector.h"
#include "MqttModule.h"

class MqttAudioEventListener : public AudioEventListener {

public:
  explicit MqttAudioEventListener(MqttModule& mqtt, AudioStatusCollector& audioStatusCollector);
  void onPlayingChanged(bool playing) override;
  void onVolumeChanged(uint8_t volume) override;

private:
  MqttModule& _mqttModule;
  AudioStatusCollector& _audioStatusCollector;
  void sendStatusUpdate();
};
