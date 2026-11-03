#pragma once

#include "MqttSender.h"
#include <gmock/gmock.h>

class MockMqttSender : public MqttSender {
public:
  MOCK_METHOD(void, sendMqttMessage, (const char* topicSuffix, const char* message), (override));
  MOCK_METHOD(void, sendMqttMessageSilent, (const char* topicSuffix, const char* message), (override));
};
