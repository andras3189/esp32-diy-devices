#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <RotaryEncoder.h>
#include <ArduinoJson.h>

#include <esp_system.h>

#include "SystemTimeConfig.h"
#include "SystemTimeModule.h"
#include "SystemTimeStatusCollector.h"
#include "WifiModule.h"
#include "FactoryResetModule.h"
#include "SettingsModule.h"

#include "secrets-network-iot.h"
#include "secrets-mqtt-server-prod.h"
// #include "secrets-mqtt-client-prod-01.h"
#include "secrets-mqtt-client-prod-04.h"

// TODO replace with debug flag
const bool debug = false;
const bool sendMqttMessages = true;
const bool sendOffEvent = false;

// mqtt
const char* mqtt_broker = MQTT_BROKER;
const int mqtt_port = MQTT_PORT;
const char* mqtt_topic = MQTT_TOPIC;
const char* mqtt_client_id = MQTT_CLIENT_ID;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASSWORD;
const uint16_t mqttKeepAliveSeconds = 30;

// pins
const int redLedPin = 4;
const int yellowLedPin = 2;
const int greenLedPin = 15;
const int rotaryEncoderClkPins[4] = {22, 19, 5, 16};
const int rotaryEncoderDtPins[4] = {23, 21, 18, 17};
const int rows[4] = {13, 12, 14, 27};
const int cols[4] = {26, 25, 33, 32};

// rotary encoders
const int rotaryEncoderCount = 4;
unsigned long encoderMqttSendFrequency[4] = {750, 450, 450, 450}; // 750 for yeelight, 50 for led
unsigned long encoderChangeDelay[4] = {250, 150, 150, 150}; // 250 for yeelight, 25 for led
unsigned long lastEncoderMqttSendMillis[4] = {0, 0, 0, 0};
int lastEncoderMqttSentValue[4] = {0, 0, 0, 0};
int lastEncoderValue[4] = {0, 0, 0, 0};
unsigned long lastEncoderValueChangeMillis[4] = {0, 0, 0, 0};

// buttons
const int rowCount = 4;
const int columnCount = 4;
bool buttonStates[4][4] = {
  {false, false, false, false},
  {false, false, false, false},
  {false, false, false, false},
  {false, false, false, false}
};
unsigned long nextButtonOffTime[4][4] = {
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0}
};
bool nextButtonOffTimeSet[4][4] = {
  {false, false, false, false},
  {false, false, false, false},
  {false, false, false, false},
  {false, false, false, false}
};
const unsigned long buttonDebounceMillis = 200;

// leds
unsigned long greenLedLastOnTime = 0;
bool greenLedState = false;
const unsigned long greenLedKeepOnTime = 500;

// device status
unsigned long lastTelemetrySendMillis = 0;
unsigned long telemetrySendFrequency = 120000; // ms. adjust this to telemetry update mqtt message frequency
bool initialStatusSent = false;
uint32_t mqttErrorCount = 0;

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;
unsigned long lastMqttLoop = 0;

WiFiClient espClient; // mqtt - no ssl
// WiFiClientSecure espClient; // mqtt + ssl
PubSubClient client(espClient);

RotaryEncoder *encoders[4] = { nullptr, nullptr, nullptr, nullptr };

void IRAM_ATTR checkEncoder0Position() {
  encoders[0]->tick();
}

void IRAM_ATTR checkEncoder1Position() {
  encoders[1]->tick();
}

void IRAM_ATTR checkEncoder2Position() {
  encoders[2]->tick();
}

void IRAM_ATTR checkEncoder3Position() {
  encoders[3]->tick();
}

esp_reset_reason_t lastResetReason;

// wifi module
WifiModule wifiModule(wifiLoopInterval);

// system time module
SystemTimeModule systemTimeModule;
SystemTimeStatusCollector systemTimeStatusCollector(systemTimeModule);

// factory reset module
FactoryResetModule factoryResetModule(greenLedPin, 10000);

// settings module
SettingsModule settingsModule(factoryResetModule);

// function definitions
void connectToMqttBroker();
void sendStatusUpdate();
void sendTelemetry();
void loopTelemetry();
void wifiConnectionCallback(WifiModule::ConnectionResult);
void loopMqtt();
void loopEncoders();
void loopButtons();
void greenLedTurnOn();
void greenLedTurnOff();
void sendMqttMessage(const char*, const char*);
void buttonStateChanged(int, int, bool);
const char* resetReasonToStr(esp_reset_reason_t reason);

void setup() {
  lastResetReason = esp_reset_reason();

  Serial.begin(115200);

  // pin modes
  pinMode(redLedPin, OUTPUT);
  pinMode(yellowLedPin, OUTPUT);
  pinMode(greenLedPin, OUTPUT);

  for (int i = 0; i < rotaryEncoderCount; i++) {
    pinMode(rotaryEncoderClkPins[i], INPUT_PULLUP);
    pinMode(rotaryEncoderDtPins[i], INPUT_PULLUP);
  }

  for (int r = 0; r < rowCount; r++) {
    pinMode(rows[r], OUTPUT);
    digitalWrite(rows[r], HIGH);
  }
  for (int c = 0; c < columnCount; c++) {
    pinMode(cols[c], INPUT_PULLUP);
  }

  digitalWrite(redLedPin, 1);
  digitalWrite(yellowLedPin, 1);
  digitalWrite(greenLedPin, 0);

  // encoders
  for (int i = 0; i < rotaryEncoderCount; i++) {
    encoders[i] = new RotaryEncoder(rotaryEncoderClkPins[i], rotaryEncoderDtPins[i], RotaryEncoder::LatchMode::FOUR3);
  }

  attachInterrupt(digitalPinToInterrupt(rotaryEncoderClkPins[0]), checkEncoder0Position, CHANGE);
  attachInterrupt(digitalPinToInterrupt(rotaryEncoderClkPins[1]), checkEncoder1Position, CHANGE);
  attachInterrupt(digitalPinToInterrupt(rotaryEncoderClkPins[2]), checkEncoder2Position, CHANGE);
  attachInterrupt(digitalPinToInterrupt(rotaryEncoderClkPins[3]), checkEncoder3Position, CHANGE);

  attachInterrupt(digitalPinToInterrupt(rotaryEncoderDtPins[0]), checkEncoder0Position, CHANGE);
  attachInterrupt(digitalPinToInterrupt(rotaryEncoderDtPins[1]), checkEncoder1Position, CHANGE);
  attachInterrupt(digitalPinToInterrupt(rotaryEncoderDtPins[2]), checkEncoder2Position, CHANGE);
  attachInterrupt(digitalPinToInterrupt(rotaryEncoderDtPins[3]), checkEncoder3Position, CHANGE);

  bool button0PressedAtStartUp = false;
  // factory reset
  if (rowCount > 0 && columnCount > 0) {
    digitalWrite(rows[0], LOW);
    button0PressedAtStartUp = digitalRead(cols[0]) == LOW;

    if (button0PressedAtStartUp) {
      factoryResetModule.checkAndPerformFactoryReset(cols[0]);
    }
    digitalWrite(rows[0], HIGH);
  }

  // wifi
  wifiModule.setConnectionCallback(wifiConnectionCallback);

  // wifi
  wifiModule.setup(button0PressedAtStartUp);

  // settings server
  settingsModule.setup();

  // system time
  systemTimeModule.setup(wifiModule.isAPMode());

  // mqtt
  // espClient.setCACert(MQTT_CA_CERT);
  // espClient.setInsecure();
  client.setServer(mqtt_broker, mqtt_port);
  client.setKeepAlive(mqttKeepAliveSeconds);

  connectToMqttBroker();

  delay(200);
}

void loop() {
  // wifi connection check
  wifiModule.loop();

  // settings server
  settingsModule.loop();

  // system time
  systemTimeModule.loop(wifiModule.isAPMode());

  // mqtt connection loop + check
  loopMqtt();

  // if (!initialStatusSent && mqttModule.isConnected()) { // TODO
  if (!initialStatusSent && client.connected()) {
    sendStatusUpdate();
    sendTelemetry();
    initialStatusSent = true;
  }

  // inputs
  loopEncoders();
  loopButtons();

  // outputs
  if (millis() - greenLedLastOnTime > greenLedKeepOnTime) {
    greenLedTurnOff();
  }

  loopTelemetry();
}

void wifiConnectionCallback(WifiModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
  case WifiModule::ConnectionResult::CONNECTED:
    digitalWrite(redLedPin, 0);
    Serial.println("red off");
    break;
  case WifiModule::ConnectionResult::NOT_CONNECTED:
    digitalWrite(redLedPin, 1);
    Serial.println("red on");
    break;
  }
}

void loopEncoders() {
  unsigned long now = millis();

  for (int i = 0; i < rotaryEncoderCount; i++) {
    encoders[i]->tick();

    int newPos = encoders[i]->getPosition();
    if (newPos != lastEncoderValue[i]) {
      if (debug) {
        Serial.printf("Encoder %d position: %d\n", i, newPos);
      }
      lastEncoderValue[i] = newPos;
      lastEncoderValueChangeMillis[i] = now;
    }

    if (now - lastEncoderValueChangeMillis[i] > encoderChangeDelay[i]) {
      if (now - lastEncoderMqttSendMillis[i] > encoderMqttSendFrequency[i]) {
        if (abs(lastEncoderValue[i] - lastEncoderMqttSentValue[i]) > 0) {
          int valueDifference = lastEncoderValue[i] - lastEncoderMqttSentValue[i];
          lastEncoderMqttSendMillis[i] = now;
          lastEncoderMqttSentValue[i] = lastEncoderValue[i];
          char message[10];
          snprintf(message, sizeof(message), "%d", valueDifference);
          char topic[50];
          snprintf(topic, sizeof(topic), "%s/rotaryencoder_%d", mqtt_topic, i);
          sendMqttMessage(topic, message);
        }
      }
    }
  }
}

void loopButtons() {
  unsigned long now = millis();

  for (int row = 0; row < rowCount; row++) {

    digitalWrite(rows[row], LOW);

    for (int column = 0; column < columnCount; column++) {
      bool buttonPressed = !digitalRead(cols[column]);

      if (buttonPressed) {
        if (!nextButtonOffTimeSet[row][column]) {
          if (!buttonStates[row][column]) {
            buttonStateChanged(row, column, true);
          }
        }
      } else {
        if (!nextButtonOffTimeSet[row][column]) {
          if (buttonStates[row][column]) {
            nextButtonOffTime[row][column] = now + buttonDebounceMillis;
            nextButtonOffTimeSet[row][column] = true;
          }
        }
      }

      if (nextButtonOffTimeSet[row][column] && now > nextButtonOffTime[row][column]) {
        nextButtonOffTimeSet[row][column] = false;
        nextButtonOffTime[row][column] = 0;
        if (!buttonPressed) {
          buttonStateChanged(row, column, false);
        }
      }
    }
    digitalWrite(rows[row], HIGH);
  }
}

void connectToMqttBroker() {
  Serial.println("Connecting to MQTT broker...");
  int failures = 0;
  while (!client.connected()) {
    char onlineTopic[50];
    snprintf(onlineTopic, sizeof(onlineTopic), "%s/online", mqtt_topic);
    if (client.connect(mqtt_client_id, mqtt_user, mqtt_password, onlineTopic, 1, true, "false")) {
      client.publish(onlineTopic, "true", true);
      Serial.println("Connected to MQTT broker");
      digitalWrite(yellowLedPin, 0);
    } else {
      Serial.printf("Connecting to mqtt broker failed with state: %d\n", client.state());
      delay(1000);
      // loopWifi();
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

void loopMqtt() {
  if (millis() - lastMqttLoop > mqttLoopInterval) {
    if (!client.connected()) {
      Serial.println("MQTT connection is lost. Trying to reconnect.");
      digitalWrite(yellowLedPin, 1);
      mqttErrorCount++;
      connectToMqttBroker();
    }
    lastMqttLoop = millis();
  }
  client.loop();
}

void buttonStateChanged(int row, int column, bool newState) {
  buttonStates[row][column] = newState;
  if (debug) {
    Serial.printf("%d - button at row %d col %d changed to: %s\n", millis(), row, column, newState ? "ON" : "OFF");
  }
  if (newState || sendOffEvent) {
    if (row == 3 and column == 3) {
      ESP.restart();
    } else {
      char topic[50];
      snprintf(topic, sizeof(topic), "%s/button_%d_%d", mqtt_topic, row, column);
      sendMqttMessage(topic, newState ? "ON" : "OFF");
    }
  }
}

void sendMqttMessage(const char* topic, const char* message) {
  if (!sendMqttMessages || client.publish(topic, message)) {
    Serial.print("Mqtt sent: ");
    Serial.print("topic: ");
    Serial.print(topic);
    Serial.print(" message: ");
    Serial.println(message);
    greenLedTurnOn();
  } else {
    Serial.println("Failed to send message");
    greenLedTurnOff();
    digitalWrite(yellowLedPin, 1);
  }
}

void sendStatusUpdate() {
  JsonDocument doc;

  int heapPercent = (ESP.getFreeHeap() * 100) / ESP.getHeapSize();
  float tempC = temperatureRead();

  doc["name"] = mqtt_topic;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = millis();
  doc["freeheap_percent"] = heapPercent;
  doc["mqtt_errors"] = mqttErrorCount;
  doc["wifi_errors"] = wifiModule.getWifiErrorCount();
  doc["temp_internal"] = tempC;

  systemTimeStatusCollector.getStatus(doc);

  doc["esp"]["lastResetReason"] = resetReasonToStr(lastResetReason);

  char payload[256];
  char topic[50];
  serializeJson(doc, payload);
  snprintf(topic, sizeof(topic), "%s/status", mqtt_topic);
  client.publish(topic, payload);
}

void loopTelemetry() {
  if (millis() - lastTelemetrySendMillis > telemetrySendFrequency) {
    sendTelemetry();
    lastTelemetrySendMillis = millis();
  }
}

void sendTelemetry() {
  JsonDocument doc;

  int heapPercent = (ESP.getFreeHeap() * 100) / ESP.getHeapSize();
  float tempC = temperatureRead();

  doc["name"] = mqtt_topic; // mqttModule.getBaseMqttTopic(); // TODO
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = millis();
  doc["freeheap_percent"] = heapPercent;
  doc["mqtt_errors"] = mqttErrorCount; // mqttModule.getMqttErrorCount(); // TODO
  doc["wifi_errors"] = wifiModule.getWifiErrorCount();
  doc["temp_internal"] = tempC;

  char payload[512];
  char topic[50]; // TODO remove
  serializeJson(doc, payload);
  snprintf(topic, sizeof(topic), "%s/telemetry", mqtt_topic);  // TODO remove
  client.publish(topic, payload);  // TODO remove
  // mqttModule.sendMqttMessageSilent("telemetry", payload); // TODO uncomment
}

void greenLedTurnOn() {
  digitalWrite(greenLedPin, 1);
  greenLedLastOnTime = millis();
  greenLedState = true;
}

void greenLedTurnOff() {
  digitalWrite(greenLedPin, 0);
  greenLedState = false;
}

const char* resetReasonToStr(esp_reset_reason_t reason) {
  switch (reason) {
  case ESP_RST_POWERON:
    return "POWERON";
  case ESP_RST_SW:
    return "SOFTWARE";
  case ESP_RST_PANIC:
    return "PANIC";
  case ESP_RST_INT_WDT:
    return "INT_WDT";
  case ESP_RST_TASK_WDT:
    return "TASK_WDT";
  case ESP_RST_WDT:
    return "WDT";
  case ESP_RST_DEEPSLEEP:
    return "DEEPSLEEP";
  case ESP_RST_BROWNOUT:
    return "BROWNOUT";
  case ESP_RST_SDIO:
    return "SDIO";
  default:
    return "UNKNOWN";
  }
}
