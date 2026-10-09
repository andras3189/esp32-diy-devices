#include "MqttModule.h"

#include <WiFi.h>

MqttModule::MqttModule(unsigned long loopInterval) : _loopInterval(loopInterval) {
  memset(_caCertBuffer, 0, sizeof(_caCertBuffer));
}

void MqttModule::setup(WiFiClient& espClient, WiFiClientSecure& espClientSsl) {
  loadFromPreferences();
  if (!_config.active) {
    return;
  }
  if (_config.ssl) {
    if (_config.sslInsecure) {
      espClientSsl.setInsecure();
      Serial.println("MQTT SSL: Insecure mode (certificate validation disabled)");
    } else {
      memset(_caCertBuffer, 0, sizeof(_caCertBuffer));

      if (LittleFS.begin(true) && LittleFS.exists("/mqtt_ca.crt")) {
        File certFile = LittleFS.open("/mqtt_ca.crt", "r");
        if (certFile) {
          size_t size = certFile.size();
          if (size >= sizeof(_caCertBuffer)) {
            size = sizeof(_caCertBuffer) - 1;
          }
          certFile.readBytes(_caCertBuffer, size);
          _caCertBuffer[size] = '\0';
          certFile.close();
        }
      }

      if (strlen(_caCertBuffer) > 0) {
        espClientSsl.setCACert(_caCertBuffer);
        Serial.println("MQTT SSL: Using custom CA certificate from file system");
      } else {
        espClientSsl.setInsecure();
        Serial.println("MQTT SSL: No CA certificate configured, falling back to insecure mode");
      }
    }
    _client.setClient(espClientSsl);
  } else {
    _client.setClient(espClient);
  }
  espClient.setTimeout(5000);
  espClientSsl.setTimeout(5000);
  _client.setServer(_config.broker, _config.port);
  _client.setKeepAlive(_config.keepAliveSeconds);
  _client.setBufferSize(_config.bufferSize);
  // _client.setSocketTimeout(15);
}

void MqttModule::loadFromPreferences() {
  _preferences.begin("mqtt", true);

  char broker[65] = "";
  char baseTopic[65] = "";
  char commonBaseTopic[65] = "";
  char clientId[65] = "";
  char user[65] = "";
  char password[65] = "";

  size_t brokerRead = _preferences.getBytes("broker", broker, sizeof(broker) - 1);
  _config.port = _preferences.getInt("port", _config.port);
  size_t baseTopicRead = _preferences.getBytes("baseTopic", baseTopic, sizeof(baseTopic) - 1);
  size_t commonBaseTopicRead = _preferences.getBytes("cBaseTopic", commonBaseTopic, sizeof(commonBaseTopic) - 1);
  size_t clientIdRead = _preferences.getBytes("clientId", clientId, sizeof(clientId) - 1);
  size_t userRead = _preferences.getBytes("user", user, sizeof(user) - 1);
  size_t passwordRead = _preferences.getBytes("pw", password, sizeof(password) - 1);
  _config.keepAliveSeconds = _preferences.getInt("keepAliveSec", _config.keepAliveSeconds);
  _config.bufferSize = _preferences.getInt("bufferSize", _config.bufferSize);
  _config.active = _preferences.getBool("active", false);
  _config.ssl = _preferences.getBool("ssl", false);
  _config.sslInsecure = _preferences.getBool("sslInsecure", false);

  _preferences.end();

  if (brokerRead > 0) {
    strncpy(_config.broker, broker, sizeof(_config.broker) - 1);
    _config.broker[sizeof(_config.broker) - 1] = '\0';
  }
  if (baseTopicRead > 0) {
    strncpy(_config.baseTopic, baseTopic, sizeof(_config.baseTopic) - 1);
    _config.baseTopic[sizeof(_config.baseTopic) - 1] = '\0';
  }
  if (commonBaseTopicRead > 0) {
    strncpy(_config.commonBaseTopic, commonBaseTopic, sizeof(_config.commonBaseTopic) - 1);
    _config.commonBaseTopic[sizeof(_config.commonBaseTopic) - 1] = '\0';
  }
  if (clientIdRead > 0) {
    strncpy(_config.clientId, clientId, sizeof(_config.clientId) - 1);
    _config.clientId[sizeof(_config.clientId) - 1] = '\0';
  }
  if (userRead > 0) {
    strncpy(_config.user, user, sizeof(_config.user) - 1);
    _config.user[sizeof(_config.user) - 1] = '\0';
  }
  if (passwordRead > 0) {
    strncpy(_config.password, password, sizeof(_config.password) - 1);
    _config.password[sizeof(_config.password) - 1] = '\0';
  }
}

void MqttModule::connectToMqttBroker() {
  if (!_config.active) {
    return;
  }
  Serial.println("Connecting to MQTT broker...");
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
  }
  _lastReconnectAttempt = millis();
}

void MqttModule::loopMqtt(bool isAPMode) {
  if (!_config.active || isAPMode) {
    return;
  }
  if (millis() - _lastMqttLoop > _loopInterval) {
    if (!_client.connected()) {
      if (_connected) {
        Serial.println("MQTT connection is lost");
        _connected = false;
        if (_connectionCallback) {
          _connectionCallback(ConnectionResult::NOT_CONNECTED);
        }
        _mqttErrorCount++;
      }
      if (WiFi.status() == WL_CONNECTED && (millis() - _lastReconnectAttempt > 30000 || _lastReconnectAttempt == 0)) {
        connectToMqttBroker();
      }
    }
    _lastMqttLoop = millis();
  }
  _client.loop();
}

void MqttModule::sendMqttMessage(const char* topicSuffix, const char* message) {
  if (!_config.active) {
    return;
  }
  char fullTopic[100];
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
  char fullTopic[100];
  getMqttTopic(fullTopic, sizeof(fullTopic), topicSuffix);
  _client.publish(fullTopic, message);
}

void MqttModule::setMqttCallback(MqttCallback callback) {
  if (!_config.active) {
    return;
  }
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
