#pragma once

#include <ArduinoJson.h>

#include "AudioModule.h"
#include "mqtt/MqttPublisher.h"
#include "mqtt/MqttSubscriber.h"
#include "log/Logger.h"

class AudioMqttSubscriber : public MqttSubscriber {
public:
  explicit AudioMqttSubscriber(MqttPublisher& mqttPublisher, AudioModule& audioModule, Logger& logger);

  void setup(const char* baseTopic) override;

  void getTopics(const char*** topics, size_t* count) override;

  void mqttCallback(char* topic, uint8_t* payload, unsigned int length) override;

protected:
  MqttPublisher& _mqttPublisher;
  AudioModule& _audioModule;
  Logger& _logger;
  const char* _baseTopic;

  static constexpr size_t MAX_TOPICS = 5; // change this when adding new topics which are subscribed
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _rootTopic[50];
  char _generalCommandTopic[50];
  char _playFileTopic[50];
  char _playHostTopic[50];
  char _setVolumeTopic[50];

private:
  int getSinkIndex(const char* topic, const char* baseTopic);
};
