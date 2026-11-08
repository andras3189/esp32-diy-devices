#pragma once
#include <Arduino.h>

class MqttSubscriber {
public:
  virtual ~MqttSubscriber() = default;

  virtual void setup(const char* baseTopic) = 0;

  virtual void getTopics(const char*** topics, size_t* count) = 0;

  virtual void mqttCallback(char* topic, byte* payload, unsigned int length) = 0;
};
