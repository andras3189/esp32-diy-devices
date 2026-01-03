#pragma once

#include "ClockModule.h"
#include "MqttModule.h"
#include "MqttSubscriber.h"

class ClockMqttSubscriber : public MqttSubscriber {
public:
  explicit ClockMqttSubscriber(MqttModule& mqttModule, ClockModule& clockModule, const char* baseTopic);

  void getTopics(const char*** topics, size_t* count) override;

  void mqttCallback(char* topic, byte* payload, unsigned int length) override;

private:
  MqttModule& _mqttModule;
  ClockModule& _clockModule;
  const char* _baseTopic;

  static constexpr size_t MAX_TOPICS = 3; // change this when adding new topics
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _timeTopic[50];
  char _timeZoneTopic[50];
  char _brightnessTopic[50];
};
