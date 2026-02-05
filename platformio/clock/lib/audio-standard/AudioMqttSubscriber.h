#pragma once

#include "AudioModule.h"
#include "MqttModule.h"
#include "MqttSubscriber.h"

class AudioMqttSubscriber : public MqttSubscriber {
public:
  explicit AudioMqttSubscriber(MqttModule& mqttModule, AudioModule& audioModule, const char* baseTopic);

  void getTopics(const char*** topics, size_t* count) override;

  void mqttCallback(char* topic, byte* payload, unsigned int length) override;

protected:
  MqttModule& _mqttModule;
  AudioModule& _audioModule;
  const char* _baseTopic;

  static constexpr size_t MAX_TOPICS = 10; // change this when adding new topics
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _playFileTopic[50];
  char _playHostTopic[50];
  char _setVolumeTopic[50];
};
