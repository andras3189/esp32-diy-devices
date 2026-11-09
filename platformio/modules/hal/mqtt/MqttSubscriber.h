#pragma once

#include <stdint.h>
#include <stdlib.h>

class MqttSubscriber {
public:
  virtual ~MqttSubscriber() = default;

  virtual void setup(const char* baseTopic) = 0;

  virtual void getTopics(const char*** topics, size_t* count) = 0;

  virtual void mqttCallback(char* topic, uint8_t* payload, unsigned int length) = 0;
};
