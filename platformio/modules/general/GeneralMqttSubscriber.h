#pragma once

#include "GeneralModule.h"
#include "MqttModule.h"
#include "mqtt/MqttSubscriber.h"

class GeneralMqttSubscriber : public MqttSubscriber {
public:
  explicit GeneralMqttSubscriber(MqttModule& mqttModule, GeneralModule& generalModule);

  void setup(const char* baseTopic) override;
  void getTopics(const char*** topics, size_t* count) override;
  void mqttCallback(char* topic, uint8_t* payload, unsigned int length) override;

private:
  MqttModule& _mqttModule;
  GeneralModule& _generalModule;
  const char* _baseTopic = nullptr;

  static constexpr size_t MAX_TOPICS = 1; // increase this with new topics
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _commandTopic[100];
};
