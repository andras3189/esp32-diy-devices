#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <RotaryEncoder.h>
#include <ArduinoJson.h>

#include "FactoryResetModule.h"
#include "SettingsModule.h"

#include "secrets-network-iot.h"
#include "secrets-mqtt-server-prod.h"
// #include "secrets-mqtt-client-prod-01.h"
#include "secrets-mqtt-client-prod-04.h"

const bool debug = false;
const bool sendMqttMessages = true;
const bool sendOffEvent = false;

// wifi
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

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
unsigned long lastStatusUpdateMillis = 0;
unsigned long statusUpdateFrequency = 120000; // ms. adjust this to status update mqtt message frequency
uint32_t mqttErrorCount = 0;
uint32_t wifiErrorCount = 0;

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;
unsigned long lastWifiLoop = 0;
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

// factory reset module
FactoryResetModule factoryResetModule(greenLedPin, 10000);

// settings module
SettingsModule settingsModule(factoryResetModule);

// function definitions
void connectToWifi();
void connectToMqttBroker();
void sendStatusUpdate();
void loopWifi();
void loopMqtt();
void loopEncoders();
void loopButtons();
void greenLedTurnOn();
void greenLedTurnOff();
void loopStatusUpdate();
void sendMqttMessage(const char*, const char*);
void buttonStateChanged(int, int, bool);

void setup() {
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

  // factory reset
  if (rowCount > 0 && columnCount > 0) {
    digitalWrite(rows[0], LOW);
    bool button0PressedAtStartUp = digitalRead(cols[0]) == LOW;

    if (button0PressedAtStartUp) {
      factoryResetModule.checkAndPerformFactoryReset(cols[0]);
    }
    digitalWrite(rows[0], HIGH);
  }

  // wifi
  connectToWifi();

  // settings server
  settingsModule.setup();

  // mqtt
  // espClient.setCACert(MQTT_CA_CERT);
  // espClient.setInsecure();
  client.setServer(mqtt_broker, mqtt_port);
  client.setKeepAlive(mqttKeepAliveSeconds);

  connectToMqttBroker();

  delay(500);

  sendStatusUpdate();
}

void loop() {
  // wifi connection check
  loopWifi();

  // settings server
  settingsModule.loop();

  // mqtt connection loop + check
  loopMqtt();

  // inputs
  loopEncoders();
  loopButtons();

  // outputs
  if (millis() - greenLedLastOnTime > greenLedKeepOnTime) {
    greenLedTurnOff();
  }

  loopStatusUpdate();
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

void connectToWifi() {
  digitalWrite(redLedPin, 1);

  int failures = 0;
  bool connected = false;
  bool firstLoop = true;
  wl_status_t previousWifiStatus = WL_STOPPED;
  while (!connected) {
    wl_status_t currentWifiStatus = WiFi.status();
    switch (currentWifiStatus) {
      case WL_DISCONNECTED:
      case WL_STOPPED:
        if (firstLoop || (previousWifiStatus != WL_DISCONNECTED && previousWifiStatus != WL_STOPPED)) {
          Serial.println("Connecting to WiFi");
          WiFi.mode(WIFI_MODE_STA);
          WiFi.begin(ssid, password);
          WiFi.setAutoReconnect(true);
          // disabling sleep will increase rssi but also device temperature
          // WiFi.setSleep(false);
        } else {
          delay(1000);
          failures++;
          if (failures % 60 == 0) {
            Serial.println("Restarting device");
            ESP.restart();
          }
        }
      case WL_IDLE_STATUS:
        delay(500);
        Serial.print(".");
        failures++;
        if (failures % 60 == 0) {
          Serial.println("Restarting device");
          ESP.restart();
        }
        break;
      case WL_CONNECTED:
        Serial.println("\nWiFi connected");
        Serial.print("IP address: ");
        Serial.println(WiFi.localIP());
        digitalWrite(redLedPin, 0);
        connected = true;
        break;
      case WL_CONNECT_FAILED:
        delay(900);
        Serial.println("\nConnection failed");
        WiFi.disconnect();
        delay(100);
        failures++;
        if (failures % 10 == 0) {
          delay(4000);
        }
        if (failures % 60 == 0) {
          Serial.println("Restarting device");
          ESP.restart();
        }
        break;
      case WL_CONNECTION_LOST:
        delay(900);
        Serial.println("Connection lost");
        WiFi.disconnect();
        delay(100);
        failures++;
        if (failures % 10 == 0) {
          delay(5000);
          Serial.println("Restarting device");
          ESP.restart();
        }
        break;
      case WL_NO_SSID_AVAIL:
        delay(5000);
        Serial.println("No SSID available");
        WiFi.disconnect();
        delay(100);
        failures++;
        if (failures % 10 == 0) {
          delay(15000);
        }
        if (failures % 100 == 0) {
          Serial.println("Restarting device");
          ESP.restart();
        }
        break;
      default:
        Serial.printf("\nUnhandled wifi status: %d\n", WiFi.status());
        delay(5000);
        Serial.println("Restarting device");
        ESP.restart();
        break;
    }
    firstLoop = false;
    previousWifiStatus = currentWifiStatus;
  }
}

void loopWifi() {
  if (millis() - lastWifiLoop > wifiLoopInterval) {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.printf("Wifi connection failed with state %d\n", WiFi.status());
      wifiErrorCount++;
      connectToWifi();
    }
    lastWifiLoop = millis();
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
      loopWifi();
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

void loopStatusUpdate() {
  if (millis() - lastStatusUpdateMillis > statusUpdateFrequency) {
    sendStatusUpdate();
    lastStatusUpdateMillis = millis();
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
  doc["wifi_errors"] = wifiErrorCount;
  doc["temp_internal"] = tempC;

  char payload[256];
  char topic[50];
  serializeJson(doc, payload);
  snprintf(topic, sizeof(topic), "%s/status", mqtt_topic);
  client.publish(topic, payload);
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
