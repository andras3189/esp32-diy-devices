#include "ClockMqttSubscriber.h"

ClockMqttSubscriber::ClockMqttSubscriber(MqttModule& mqttModule, ClockModule& clockModule, Logger& logger)
    : _mqttModule(mqttModule), _clockModule(clockModule), _logger(logger) {}

void ClockMqttSubscriber::setup(const char* baseTopic) {
  _baseTopic = baseTopic;
  snprintf(_brightnessTopic, sizeof(_brightnessTopic), "%s/%s", _baseTopic, "command/brightness");

  _topics[_topicCount++] = _brightnessTopic;
}

void ClockMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void ClockMqttSubscriber::mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, _brightnessTopic) == 0) {
    char buf[16];
    if (length >= sizeof(buf)) {
      _logger.warn("Brightness payload too long\n");
      return;
    }
    if (length > 0) {
      memcpy(buf, payload, length);
      buf[length] = '\0';

      int brightness = atoi(buf);
      _clockModule.setBrightness((uint8_t)brightness);
    }
  }
}
