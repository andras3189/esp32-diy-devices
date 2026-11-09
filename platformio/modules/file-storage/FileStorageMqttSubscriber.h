#pragma once

#include <ArduinoJson.h>

#include "FileStorageModule.h"
#include "MqttModule.h"
#include "mqtt/MqttSubscriber.h"

class FileStorageMqttSubscriber : public MqttSubscriber {
public:
  explicit FileStorageMqttSubscriber(MqttModule& mqttModule, FileStorageModule& fileStorageModule);

  void setup(const char* baseTopic) override;
  void getTopics(const char*** topics, size_t* count) override;
  void mqttCallback(char* topic, uint8_t* payload, unsigned int length) override;

private:
  MqttModule& _mqttModule;
  FileStorageModule& _fileStorageModule;
  const char* _baseTopic = nullptr;

  static constexpr size_t MAX_TOPICS = 2;
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  char _commandTopic[64];
};
