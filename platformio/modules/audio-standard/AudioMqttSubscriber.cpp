#include "AudioMqttSubscriber.h"

AudioMqttSubscriber::AudioMqttSubscriber(MqttPublisher& mqttPublisher, AudioModule& audioModule, Logger& logger)
    : _mqttPublisher(mqttPublisher), _audioModule(audioModule), _logger(logger) {
}

void AudioMqttSubscriber::setup(const char* baseTopic) {
  _baseTopic = baseTopic;
  snprintf(_rootTopic, sizeof(_rootTopic), "%s/%s", _baseTopic, "command/audio/#");
  snprintf(_generalCommandTopic, sizeof(_generalCommandTopic), "%s/%s", _baseTopic, "command/audio");
  snprintf(_playFileTopic, sizeof(_playFileTopic), "%s/%s", _baseTopic, "command/audio/playFile");
  snprintf(_playHostTopic, sizeof(_playHostTopic), "%s/%s", _baseTopic, "command/audio/playHost");
  snprintf(_setVolumeTopic, sizeof(_setVolumeTopic), "%s/%s", _baseTopic, "command/audio/volume");

  _topics[_topicCount++] = _rootTopic;
}

void AudioMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void AudioMqttSubscriber::mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, _generalCommandTopic) == 0) {
    if (length == 0) {
      _logger.warn("General command: empty payload");
      return;
    }

    const size_t maxLength = 32;
    if (length >= maxLength) {
      _logger.warn("General command: Payload too long");
      return;
    }

    char command[maxLength];
    memcpy(command, payload, length);
    command[length] = '\0';

    if (strcmp(command, "stop") == 0) {
      _audioModule.stop();
    }
    if (strcmp(command, "pause") == 0) {
      _audioModule.pause();
    }
    if (strcmp(command, "resume") == 0) {
      _audioModule.resume();
    }
  }

  if (strcmp(topic, _playFileTopic) == 0) {
    if (length == 0) {
      _logger.warn("Play audio: empty payload");
      return;
    }

    const size_t maxLength = 512;
    if (length >= maxLength) {
      _logger.warn("Play audio: Payload too long");
      return;
    }

    char payloadStr[maxLength];
    memcpy(payloadStr, payload, length);
    payloadStr[length] = '\0';

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payloadStr);
    if (error) {
      _logger.warn("Play audio: JSON parse failed: %s", error.c_str());
      return;
    }

    const char* path = doc["path"];
    if (!path) {
      _logger.warn("Play audio: missing 'path' field");
      return;
    }

    int sinkIndex = doc["sink"] | -1;
    uint64_t playStartTime = doc["startAt"].as<uint64_t>() | (uint64_t)0;

    _logger.info("Playing file: %s on Sink: %d, startAt: %llu", path, sinkIndex, static_cast<unsigned long long>(playStartTime));

    _audioModule.playFile(path, sinkIndex, playStartTime);
  }
  if (strcmp(topic, _playHostTopic) == 0) {
    if (length == 0) {
      _logger.warn("Play audio: empty payload");
      return;
    }

    const size_t maxLength = 512;
    if (length >= maxLength) {
      _logger.warn("Play audio: Payload too long");
      return;
    }

    char payloadStr[maxLength];
    memcpy(payloadStr, payload, length);
    payloadStr[length] = '\0';

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payloadStr);
    if (error) {
      _logger.warn("Play audio: JSON parse failed: %s", error.c_str());
      return;
    }

    const char* url = doc["url"];
    if (!url) {
      _logger.warn("Play audio: missing 'url' field");
      return;
    }

    int sinkIndex = doc["sink"] | -1;
    uint64_t playStartTime = doc["startAt"].as<uint64_t>() | (uint64_t)0;

    _logger.info("Playing file from url: %s on Sink: %d, startAt: %llu", url, sinkIndex,
                 static_cast<unsigned long long>(playStartTime));

    _audioModule.playHost(url, sinkIndex, playStartTime);
  }
  if (strncmp(topic, _setVolumeTopic, strlen(_setVolumeTopic)) == 0) {
    if (length == 0) {
      _logger.warn("Set volume: empty payload");
      return;
    }

    const size_t maxLength = 5;
    if (length >= maxLength) {
      _logger.warn("Set volume: Value too long");
      return;
    }

    char volumeStr[maxLength];

    memcpy(volumeStr, payload, length);
    volumeStr[length] = '\0';

    int sinkIndex = getSinkIndex(topic, _setVolumeTopic);

    int volume = atoi(volumeStr);
    _audioModule.setVolume(volume, sinkIndex);
  }
}

int AudioMqttSubscriber::getSinkIndex(const char* topic, const char* baseTopic) {
  if (strlen(topic) <= strlen(baseTopic)) {
    return -1;
  }

  const char* lastSlash = strrchr(topic, '/');
  if (lastSlash && (lastSlash > topic + strlen(baseTopic) - 1)) {
    return atoi(lastSlash + 1);
  }
  return -1;
}
