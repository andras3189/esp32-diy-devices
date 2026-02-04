#include "AudioMqttSubscriber.h"

AudioMqttSubscriber::AudioMqttSubscriber(MqttModule& mqttModule, AudioModule& audioModule, const char* baseTopic)
    : _mqttModule(mqttModule), _audioModule(audioModule), _baseTopic(baseTopic) {
  snprintf(_playFileTopic, sizeof(_playFileTopic), "%s/%s", _baseTopic, "command/audio/playFile");
  snprintf(_playHostTopic, sizeof(_playHostTopic), "%s/%s", _baseTopic, "command/audio/playHost");

  _topics[_topicCount++] = _playFileTopic;
  _topics[_topicCount++] = _playHostTopic;
}

void AudioMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void AudioMqttSubscriber::mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, _playFileTopic) == 0) {
    if (length == 0) {
      Serial.println("Error: Play audio: empty payload");
      return;
    }

    const size_t maxLength = 64;
    if (length >= maxLength) {
      Serial.println("Error: Play audio: Path too long");
      return;
    }

    char path[maxLength];
    memcpy(path, payload, length);
    path[length] = '\0';

    Serial.print("Playing file: ");
    Serial.println(path);

    _audioModule.playFile(path);
  }
  if (strcmp(topic, _playHostTopic) == 0) {
    if (length == 0) {
      Serial.println("Error: Play audio: empty payload");
      return;
    }

    const size_t maxLength = 256;
    if (length >= maxLength) {
      Serial.println("Error: Play audio: Url too long");
      return;
    }

    char url[maxLength];
    memcpy(url, payload, length);
    url[length] = '\0';

    Serial.print("Playing file from url: ");
    Serial.println(url);

    _audioModule.playHost(url);
  }
}
