#include "FileStorageMqttSubscriber.h"

FileStorageMqttSubscriber::FileStorageMqttSubscriber(MqttPublisher& mqttPublisher, FileStorageModule& fileStorageModule, Logger& logger)
    : _mqttPublisher(mqttPublisher), _fileStorageModule(fileStorageModule), _logger(logger) {
  _commandTopic[0] = '\0';
}

void FileStorageMqttSubscriber::setup(const char* baseTopic) {
  _baseTopic = baseTopic;
  snprintf(_commandTopic, sizeof(_commandTopic), "%s/command/fs", _baseTopic);
  _topics[0] = _commandTopic;
  _topicCount = 1;
}

void FileStorageMqttSubscriber::getTopics(const char*** topics, size_t* count) {
  *count = _topicCount;
  *topics = _topics;
}

void FileStorageMqttSubscriber::mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, _commandTopic) != 0) {
    return;
  }

  if (length == 0) {
    _logger.println("FileStorageMqttSubscriber: Empty payload");
    return;
  }

  constexpr size_t MAX_PAYLOAD_LEN = 512;
  if (length >= MAX_PAYLOAD_LEN) {
    _logger.println("FileStorageMqttSubscriber: Payload too long");
    return;
  }

  char payloadStr[MAX_PAYLOAD_LEN];
  memcpy(payloadStr, payload, length);
  payloadStr[length] = '\0';

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, payloadStr);
  if (error) {
    _logger.printf("FileStorageMqttSubscriber: JSON parse failed: %s\n", error.c_str());
    return;
  }

  const char* action = doc["action"];
  if (!action) {
    _logger.println("FileStorageMqttSubscriber: Missing 'action' field");
    return;
  }

  if (strcmp(action, "upload") == 0) {
    const char* url = doc["url"];
    const char* target = doc["target"];
    if (!target) {
      target = doc["filename"];
    }
    if (!url || !target) {
      _logger.println("FileStorageMqttSubscriber: Upload action missing 'url' or 'target'/'filename'");
      return;
    }
    _fileStorageModule.requestUpload(url, target);
  } else if (strcmp(action, "delete") == 0) {
    const char* filename = doc["filename"];
    if (!filename) {
      filename = doc["target"];
    }
    if (!filename) {
      _logger.println("FileStorageMqttSubscriber: Delete action missing 'filename'");
      return;
    }
    _fileStorageModule.requestDelete(filename);
  } else if (strcmp(action, "list") == 0) {
    _fileStorageModule.requestList();
  } else {
    _logger.printf("FileStorageMqttSubscriber: Unknown action '%s'\n", action);
  }
}
