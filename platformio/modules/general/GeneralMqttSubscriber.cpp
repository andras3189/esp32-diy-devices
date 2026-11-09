#include "GeneralMqttSubscriber.h"

GeneralMqttSubscriber::GeneralMqttSubscriber(MqttModule& mqttModule, GeneralModule& generalModule)
    : _mqttModule(mqttModule), _generalModule(generalModule) {}

void GeneralMqttSubscriber::setup(const char* baseTopic) {
  _baseTopic = baseTopic;
  _topicCount = 0;

  _mqttModule.getMqttTopic(_commandTopic, sizeof(_commandTopic), "command");
  _topics[_topicCount++] = _commandTopic;
}

void GeneralMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void GeneralMqttSubscriber::mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, _commandTopic) == 0) {
    char buf[32];

    if (length >= sizeof(buf)) {
      return;
    }

    memcpy(buf, payload, length);
    buf[length] = '\0';

    if (strcmp(buf, "status_update") == 0) {
      _generalModule.triggerStatusUpdate();
    } else if (strcmp(buf, "telemetry_update") == 0) {
      _generalModule.triggerTelemetryUpdate();
    } else if (strcmp(buf, "restart") == 0) {
      _generalModule.restart();
    }
  }
}
