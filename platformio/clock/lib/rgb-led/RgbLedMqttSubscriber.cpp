#include "RgbLedMqttSubscriber.h"

RgbLedMqttSubscriber::RgbLedMqttSubscriber(MqttModule& mqttModule, RgbLedModule& rgbLedModule, const char* baseTopic)
    : _mqttModule(mqttModule), _rgbLedModule(rgbLedModule), _baseTopic(baseTopic) {
  const char* name = rgbLedModule.getName();
  snprintf(_rootTopic, sizeof(_rootTopic), "%s/%s/%s/#", _baseTopic, "command/rgb", name);
  snprintf(_setEnabledTopic, sizeof(_setEnabledTopic), "%s/%s/%s/%s", _baseTopic, "command/rgb", name, "enabled");
  snprintf(_setBrightnessTopic, sizeof(_setBrightnessTopic), "%s/%s/%s/%s", _baseTopic, "command/rgb", name, "brightness");
  snprintf(_setColorTopic, sizeof(_setColorTopic), "%s/%s/%s/%s", _baseTopic, "command/rgb", name, "color");

  _topics[_topicCount++] = _rootTopic;
}

void RgbLedMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void RgbLedMqttSubscriber::mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, _setEnabledTopic) == 0) {
    if (length == 0) {
      Serial.println("Error: Set rgb enabled: Empty payload");
      return;
    }

    const size_t maxLength = 8;
    if (length >= maxLength) {
      Serial.println("Error: Set rgb enabled: Payload too long");
      return;
    }

    char buf[maxLength];
    memcpy(buf, payload, length);
    buf[length] = '\0';

    int enabled = atoi(buf);

    _rgbLedModule.setEnabled(enabled != 0);
  }
  if (strcmp(topic, _setBrightnessTopic) == 0) {
    if (length == 0) {
      Serial.println("Error: Rgb led: Empty payload");
      return;
    }

    const size_t maxLength = 8;
    if (length >= maxLength) {
      Serial.println("Error: Rgb led: Payload too long");
      return;
    }

    char buf[maxLength];
    memcpy(buf, payload, length);
    buf[length] = '\0';

    int brightness = atoi(buf);
    _rgbLedModule.setBrightness((uint8_t)brightness);
  }
  if (strncmp(topic, _setColorTopic, strlen(_setColorTopic)) == 0) {
    if (length == 0) {
      Serial.println("Error: Set rgb color: empty payload");
      return;
    }

    const size_t maxLength = 32;
    if (length >= maxLength) {
      Serial.println("Error: Set rgb color: Value too long");
      return;
    }

    char buf[maxLength];
    memcpy(buf, payload, length);
    buf[length] = '\0';

    int r, g, b;
    if (sscanf(buf, "%d,%d,%d", &r, &g, &b) == 3) {
      int ledIndex = getLedIndex(topic, _setColorTopic);

      if (ledIndex >= 0) {
        _rgbLedModule.setColor(ledIndex, (uint8_t)r, (uint8_t)g, (uint8_t)b);
      } else {
        Serial.println("Error: Missing or invalid LED index in topic");
      }
    } else {
      Serial.println("Error: Invalid color format. Expected r,g,b");
    }
  }
}

int RgbLedMqttSubscriber::getLedIndex(const char* topic, const char* baseTopic) {
  if (strlen(topic) <= strlen(baseTopic)) {
    return -1;
  }

  char* lastSlash = strrchr(topic, '/');
  if (lastSlash && (lastSlash > topic + strlen(baseTopic) - 1)) {
    return atoi(lastSlash + 1);
  }
  return -1;
}
