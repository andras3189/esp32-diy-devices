#include "ClockMqttSubscriber.h"

ClockMqttSubscriber::ClockMqttSubscriber(MqttModule& mqttModule, ClockModule& clockModule, const char* baseTopic)
    : _mqttModule(mqttModule), _clockModule(clockModule), _baseTopic(baseTopic) {
  snprintf(_timeTopic, sizeof(_timeTopic), "%s/%s", _baseTopic, "command/time");
  snprintf(_timeZoneTopic, sizeof(_timeZoneTopic), "%s/%s", _baseTopic, "command/timezone");
  snprintf(_brightnessTopic, sizeof(_brightnessTopic), "%s/%s", _baseTopic, "command/brightness");

  _topics[_topicCount++] = _timeTopic;
  _topics[_topicCount++] = _timeZoneTopic;
  _topics[_topicCount++] = _brightnessTopic;
}

void ClockMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void ClockMqttSubscriber::mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, _timeTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 3) {
      unsigned long timestampFromServer = msg.toInt();
      _clockModule.setServerTime(timestampFromServer);
    }
  } else if (strcmp(topic, _timeZoneTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 0) {
      unsigned long timeZoneFromServer = msg.toInt();
      _clockModule.setServerTimeZone(timeZoneFromServer);
    }
  } else if (strcmp(topic, _brightnessTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 0) {
      uint8_t brightness = msg.toInt();
      _clockModule.setBrightness(brightness);
    }
  }
}
