#pragma once

#include <stdint.h>

struct MqttConfig {
  const char* broker;
  int port;
  bool ssl;
  const char* baseTopic;
  const char* commonBaseTopic;
  const char* clientId;
  const char* user;
  const char* password;
  uint16_t keepAliveSeconds;
  bool active;
  uint16_t bufferSize;
};
