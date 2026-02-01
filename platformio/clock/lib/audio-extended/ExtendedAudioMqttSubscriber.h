#pragma once

#include "AudioMqttSubscriber.h"
#include "ExtendedAudioModule.h"

class ExtendedAudioMqttSubscriber : public AudioMqttSubscriber {
public:
  ExtendedAudioMqttSubscriber(
      MqttModule& mqttModule,
      ExtendedAudioModule& audioModule,
      const char* baseTopic,
    const char* openAiApiKey);

  void mqttCallback(char* topic, byte* payload, unsigned int length) override;

private:
  ExtendedAudioModule& _extendedAudioModule;
  const char* _openAiApiKey;
  char _playSpeechOpenAiTopic[50];
};
