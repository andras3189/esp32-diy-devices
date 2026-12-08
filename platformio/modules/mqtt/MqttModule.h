#pragma once

#include <Arduino.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <LittleFS.h>

#include "MqttConfig.h"
#include "log/Logger.h"
#include "mqtt/MqttPublisher.h"

#ifndef MQTT_MAX_CERT_SIZE
#define MQTT_MAX_CERT_SIZE 4096
#endif

class MqttModule : public MqttPublisher {
public:
  enum class ConnectionResult {
    NOT_CONNECTED,
    CONNECTED
  };
  using ConnectionCallback = void (*)(ConnectionResult);
  using MqttCallback = void (*)(char*, byte*, unsigned int);
  using MessageSendCallback = void (*)(bool);

  MqttModule(unsigned long loopInterval, Logger& logger);

  void setup(WiFiClient& espClient, WiFiClientSecure& espClientSsl);
  void setMqttCallback(MqttCallback callback);
  void connectToMqttBroker();
  void loopMqtt(bool isAPMode);
  void addTopics(const char* topics[], size_t count);
  void setConnectionCallback(ConnectionCallback connectionCallback);
  void setMessageSendCallback(MessageSendCallback messageSendCallback);
  void sendMqttMessage(const char* topicSuffix, const char* message) override;
  void sendMqttMessageSilent(const char* topicSuffix, const char* message) override;
  uint32_t getMqttErrorCount() const { return _mqttErrorCount; }
  void getMqttTopic(char* out, size_t size, const char* suffix);
  bool isConnected() const { return _connected; }
  const char* getBaseMqttTopic() const {
    return _config.baseTopic;
  }
  const char* getCommonBaseMqttTopic() const {
    return _config.commonBaseTopic;
  }
  bool isActive() const { return _config.active; }
  bool isSslInsecure() const { return _config.sslInsecure; }

private:
  static constexpr size_t MAX_TOPICS = 30; // change this if needs to subscribe to more topics

  MqttConfig _config;
  Preferences _preferences;
  char _caCertBuffer[MQTT_MAX_CERT_SIZE]; // (stored in BSS, if object is global)

  void loadFromPreferences();

  unsigned long _loopInterval;
  Logger& _logger;
  unsigned long _lastMqttLoop = 0;
  unsigned long _lastReconnectAttempt = 0;
  uint32_t _mqttErrorCount = 0;
  PubSubClient _client;
  const char* _topics[MAX_TOPICS];
  size_t _topicCount = 0;
  ConnectionCallback _connectionCallback = nullptr;
  MessageSendCallback _messageSendCallback = nullptr;
  bool _connected = false;
};
