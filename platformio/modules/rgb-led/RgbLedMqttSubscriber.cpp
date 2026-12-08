#include "RgbLedMqttSubscriber.h"

RgbLedMqttSubscriber::RgbLedMqttSubscriber(MqttModule& mqttModule, RgbLedModule& rgbLedModule, Logger& logger)
    : _mqttModule(mqttModule), _rgbLedModule(rgbLedModule), _logger(logger) {}

void RgbLedMqttSubscriber::setup(const char* baseTopic) {
  _baseTopic = baseTopic;
  const char* name = _rgbLedModule.getName();
  snprintf(_rootTopic, sizeof(_rootTopic), "%s/%s/%s/#", _baseTopic, "command/rgb", name);
  snprintf(_setOfflineBrightnessTopic, sizeof(_setOfflineBrightnessTopic), "%s/%s/%s/%s", _baseTopic, "command/rgb", name, "o_br");
  snprintf(_setColorTopic, sizeof(_setColorTopic), "%s/%s/%s/%s", _baseTopic, "command/rgb", name, "color");

  _topics[_topicCount++] = _rootTopic;
}

void RgbLedMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void RgbLedMqttSubscriber::mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, _setOfflineBrightnessTopic) == 0) {
    if (length == 0) {
      _logger.warn("Rgb led offline brightness: empty payload\n");
      return;
    }

    const size_t maxLength = 8;
    if (length >= maxLength) {
      _logger.warn("Rgb led offline brightness: payload too long\n");
      return;
    }

    char buf[maxLength];
    memcpy(buf, payload, length);
    buf[length] = '\0';

    int brightness = atoi(buf);
    _rgbLedModule.setOfflineBrightness((uint8_t)brightness);
  }
  if (strncmp(topic, _setColorTopic, strlen(_setColorTopic)) == 0) {
    if (length == 0) {
      _logger.warn("Set rgb color: empty payload\n");
      return;
    }

    const size_t maxLength = 32;
    if (length >= maxLength) {
      _logger.warn("Set rgb color: value too long\n");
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
        _logger.warn("Set rgb color: missing or invalid LED index in topic: %s\n", topic);
      }
    } else {
      _logger.warn("Set rgb color: invalid color format, expected r,g,b: %s\n", buf);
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
