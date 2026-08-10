#include "MqttModule.h"

MqttModule::MqttModule(const MqttConfig& config, unsigned long loopInterval)
    : _config(config), _loopInterval(loopInterval) {}


void MqttModule::setup(WiFiClient& espClient, WiFiClientSecure& espClientSsl) {
  if (_config.ssl) {
    _client.setClient(espClientSsl);
  } else {
    _client.setClient(espClient);
  }
  _client.setServer(_config.broker, _config.port);
  _client.setKeepAlive(_config.keepAliveSeconds);
  _client.setBufferSize(_config.bufferSize);
}

void MqttModule::connectToMqttBroker(WifiModule& wifiModule) {
  if (!_config.active) {
    return;
  }
  Serial.println("Connecting to MQTT broker...");
  int failures = 0;
  while (!_client.connected()) {
    char onlineTopic[50];
    getMqttTopic(onlineTopic, sizeof(onlineTopic), "online");
    if (_client.connect(_config.clientId, _config.user, _config.password, onlineTopic, 1, true, "false")) {
      _client.publish(onlineTopic, "true", true);
      Serial.println("Connected to MQTT broker");

      for (size_t i = 0; i < _topicCount; i++) {
        _client.subscribe(_topics[i]);
      }
      _connected = true;
      if (_connectionCallback) {
        _connectionCallback(ConnectionResult::CONNECTED);
      }
    } else {
      Serial.printf("Connecting to mqtt broker failed with state: %d\n", _client.state());
      delay(1000);
      wifiModule.loop();
      failures++;
      if (failures % 10 == 0) {
        delay(4000);
      }
      if (failures % 100 == 0) {
        Serial.println("Restarting device");
        ESP.restart();
      }
    }
  }
}

void MqttModule::loopMqtt(WifiModule& wifiModule) {
  if (!_config.active) {
    return;
  }
  if (millis() - _lastMqttLoop > _loopInterval) {
    if (!_client.connected()) {
      Serial.println("MQTT connection is lost. Trying to reconnect.");
      _connected = false;
      if (_connectionCallback) {
        _connectionCallback(ConnectionResult::NOT_CONNECTED);
      }
      _mqttErrorCount++;
      connectToMqttBroker(wifiModule);
    }
    _lastMqttLoop = millis();
  }
  _client.loop();
}

void MqttModule::sendMqttMessage(const char* topicSuffix, const char* message) {
  if (!_config.active) {
    return;
  }
  char fullTopic[50];
  getMqttTopic(fullTopic, sizeof(fullTopic), topicSuffix);
  if (_client.publish(fullTopic, message)) {
    Serial.print("Mqtt sent: ");
    Serial.print("topic: ");
    Serial.print(fullTopic);
    Serial.print(" message: ");
    Serial.println(message);
    if (_messageSendCallback) {
      _messageSendCallback(true);
    }
  } else {
    Serial.println("Failed to send message");
    if (_messageSendCallback) {
      _messageSendCallback(false);
    }
  }
}

void MqttModule::sendMqttMessageSilent(const char* topicSuffix, const char* message) {
  if (!_config.active) {
    return;
  }
  char fullTopic[50];
  getMqttTopic(fullTopic, sizeof(fullTopic), topicSuffix);
  _client.publish(fullTopic, message);
}

void MqttModule::setMqttCallback(MqttCallback callback) {
  _client.setCallback(callback);
}

void MqttModule::addTopics(const char* topics[], size_t count) {
  for (size_t i = 0; i < count && _topicCount < MAX_TOPICS; ++i) {
    _topics[_topicCount++] = topics[i];
  }
}

void MqttModule::setConnectionCallback(ConnectionCallback connectionCallback) {
  _connectionCallback = connectionCallback;
}

void MqttModule::setMessageSendCallback(MessageSendCallback messageSendCallback) {
  _messageSendCallback = messageSendCallback;
}

void MqttModule::getMqttTopic(char* out, size_t size, const char* suffix) {
  snprintf(out, size, "%s/%s", _config.baseTopic, suffix);
}
