#pragma once

#include <stdint.h>

struct MqttConfig {
  char broker[65] = "";
  int port = 1883;
  bool ssl = false;
  bool sslInsecure = false;
  char baseTopic[65] = "";
  char commonBaseTopic[65] = "";
  char clientId[65] = "";
  char user[65] = "";
  char password[65] = "";
  uint16_t keepAliveSeconds = 30;
  bool active = false;
  uint16_t bufferSize = 512;
};

