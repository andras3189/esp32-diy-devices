#pragma once

#include "ClockModule.h"
#include "MqttModule.h"
#include "log/Logger.h"
#include "mqtt/MqttSubscriber.h"

class ClockMqttSubscriber : public MqttSubscriber {
public:
  ClockMqttSubscriber(MqttModule& mqttModule, ClockModule& clockModule, Logger& logger);

  void setup(const char* baseTopic) override;

  void getTopics(const char*** topics, size_t* count) override;

  void mqttCallback(char* topic, uint8_t* payload, unsigned int length) override;

private:
  MqttModule& _mqttModule;
  ClockModule& _clockModule;
  Logger& _logger;
  const char* _baseTopic;

  static constexpr size_t MAX_TOPICS = 5; // change this when adding new topics
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _brightnessTopic[50];
};
