#include "ClockMqttSubscriber.h"

ClockMqttSubscriber::ClockMqttSubscriber(MqttModule& mqttModule, ClockModule& clockModule, const char* baseTopic)
    : _mqttModule(mqttModule), _clockModule(clockModule), _baseTopic(baseTopic) {
  snprintf(_brightnessTopic, sizeof(_brightnessTopic), "%s/%s", _baseTopic, "command/brightness");

  _topics[_topicCount++] = _brightnessTopic;
}

void ClockMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void ClockMqttSubscriber::mqttCallback(char* topic, byte* payload, unsigned int length) {
if (strcmp(topic, _brightnessTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 0) {
      uint8_t brightness = msg.toInt();
      _clockModule.setBrightness(brightness);
    }
  }
}
