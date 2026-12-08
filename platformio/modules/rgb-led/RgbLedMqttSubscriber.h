#pragma once

#include "RgbLedModule.h"
#include "MqttModule.h"
#include "mqtt/MqttSubscriber.h"

class RgbLedMqttSubscriber : public MqttSubscriber {
public:
  explicit RgbLedMqttSubscriber(MqttModule& mqttModule, RgbLedModule& rgbLedModule);

  void setup(const char* baseTopic) override;

  void getTopics(const char*** topics, size_t* count) override;

  void mqttCallback(char* topic, uint8_t* payload, unsigned int length) override;

protected:
  MqttModule& _mqttModule;
  RgbLedModule& _rgbLedModule;
  const char* _baseTopic;

  static constexpr size_t MAX_TOPICS = 3; // change this when adding new topics which are subscribed
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _rootTopic[50];
  char _setOfflineBrightnessTopic[50];
  char _setColorTopic[50];

private:
  int getLedIndex(const char* topic, const char* baseTopic);
};
