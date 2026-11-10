#pragma once

#include "mqtt/MqttPublisher.h"
#include <gmock/gmock.h>

class MockMqttSender : public MqttPublisher {
public:
  MOCK_METHOD(void, sendMqttMessage, (const char* topicSuffix, const char* message), (override));
  MOCK_METHOD(void, sendMqttMessageSilent, (const char* topicSuffix, const char* message), (override));
};
