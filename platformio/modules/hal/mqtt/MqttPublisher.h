#pragma once

class MqttPublisher {
public:
  virtual ~MqttPublisher() = default;
  virtual void sendMqttMessage(const char* topicSuffix, const char* message) = 0;
  virtual void sendMqttMessageSilent(const char* topicSuffix, const char* message) = 0;
};
