#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <RotaryEncoder.h>
#include <ArduinoJson.h>

#include <esp_system.h>

#include "SystemTimeConfig.h"
#include "SystemTimeModule.h"
#include "SystemTimeStatusCollector.h"
#include "MqttModule.h"
#include "MqttTelemetryCollector.h"
#include "WifiModule.h"
#include "WifiTelemetryCollector.h"
#include "FactoryResetModule.h"
#include "SettingsModule.h"
#include "GeneralStatusCollector.h"

#ifndef DEBUG_BUTTONS
#define DEBUG_BUTTONS 0
#endif

#ifndef DEBUG_ENCODERS
#define DEBUG_ENCODERS 0
#endif

const bool sendOffEvent = false;

// mqtt
char generalCommandTopic[100];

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

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;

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
WifiTelemetryCollector wifiTelemetryCollector(wifiModule);

// system time module
SystemTimeModule systemTimeModule;
SystemTimeStatusCollector systemTimeStatusCollector(systemTimeModule);

// mqtt module
WiFiClient espClient; // mqtt - no ssl
WiFiClientSecure espClientSsl; // mqtt + ssl
MqttModule mqttModule(mqttLoopInterval);
MqttTelemetryCollector mqttTelemetryCollector(mqttModule);

// factory reset module
FactoryResetModule factoryResetModule(greenLedPin, 10000);

// settings module
SettingsModule settingsModule(factoryResetModule);

GeneralStatusCollector generalStatusCollector;

// collector lists
StatusCollector* statusCollectors[] = {
    &systemTimeStatusCollector,
    &generalStatusCollector,
};

TelemetryCollector* telemetryCollectors[] = {
    &mqttTelemetryCollector,
    &wifiTelemetryCollector,
};

// function definitions
void setupMqttTopics();
void sendTelemetry();
void loopTelemetry();
void mqttCallback(char*, byte*, unsigned int);
void sendStatusUpdate();
void wifiConnectionCallback(WifiModule::ConnectionResult);
void mqttConnectionCallback(MqttModule::ConnectionResult);
void mqttMessageSendCallback(bool);
void loopEncoders();
void loopButtons();
void greenLedTurnOn();
void greenLedTurnOff();
void buttonStateChanged(int, int, bool);
const char* resetReasonToStr(esp_reset_reason_t reason);

void setup() {
  lastResetReason = esp_reset_reason();
  generalStatusCollector.setResetReason(lastResetReason);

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
  mqttModule.setup(espClient, espClientSsl);
  setupMqttTopics();

  mqttModule.setConnectionCallback(mqttConnectionCallback);
  mqttModule.setMessageSendCallback(mqttMessageSendCallback);
  mqttModule.setMqttCallback(mqttCallback);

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
  mqttModule.loopMqtt(wifiModule.isAPMode());

  if (!initialStatusSent && mqttModule.isConnected()) {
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

void loopEncoders() {
  unsigned long now = millis();

  for (int i = 0; i < rotaryEncoderCount; i++) {
    encoders[i]->tick();

    int newPos = encoders[i]->getPosition();
    if (newPos != lastEncoderValue[i]) {
#if DEBUG_ENCODERS == 1
      Serial.printf("Encoder %d position: %d\n", i, newPos);
#endif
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
          snprintf(topic, sizeof(topic), "rotaryencoder_%d", i);
          mqttModule.sendMqttMessage(topic, message);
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

void buttonStateChanged(int row, int column, bool newState) {
  buttonStates[row][column] = newState;
#if DEBUG_BUTTONS == 1
  Serial.printf("%d - button at row %d col %d changed to: %s\n", millis(), row, column, newState ? "ON" : "OFF");
#endif
  if (newState || sendOffEvent) {
    if (row == 3 and column == 3) {
      ESP.restart();
    } else {
      char topic[50];
      snprintf(topic, sizeof(topic), "button_%d_%d", row, column);
      mqttModule.sendMqttMessage(topic, newState ? "ON" : "OFF");
    }
  }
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

void mqttConnectionCallback(MqttModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
  case MqttModule::ConnectionResult::CONNECTED:
    digitalWrite(yellowLedPin, 0);
    Serial.println("yellow off");
    break;
  case MqttModule::ConnectionResult::NOT_CONNECTED:
    digitalWrite(yellowLedPin, 1);
    Serial.println("yellow on");
    break;
  }
}

void mqttMessageSendCallback(bool success) {
  if (success) {
    greenLedTurnOn();
    Serial.println("green on");
  } else {
    digitalWrite(yellowLedPin, 1);
    greenLedTurnOff();
    Serial.println("yellow on");
    Serial.println("green off");
  }
}

void setupMqttTopics() {
  // optional place to add additional topics
  
  // general topics
  static const char* generalTopics[1];
  mqttModule.getMqttTopic(generalCommandTopic, sizeof(generalCommandTopic), "command");
  generalTopics[0] = generalCommandTopic;

  mqttModule.addTopics(generalTopics, 1);
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  // optional place to handle additional topics

  if (strcmp(topic, generalCommandTopic) == 0) {
    char buf[32];

    if (length >= sizeof(buf)) {
      return;
    }

    memcpy(buf, payload, length);
    buf[length] = '\0';

    if (strcmp(buf, "status_update") == 0) {
      sendStatusUpdate();
    }

    if (strcmp(buf, "telemetry_update") == 0) {
      sendTelemetry();
    }

    if (strcmp(buf, "restart") == 0) {
      ESP.restart();
    }
  }
}

void sendStatusUpdate() {
  JsonDocument doc;

  for (auto* collector : statusCollectors) {
    collector->getStatus(doc);
  }

  char statusPayload[512];
  serializeJson(doc, statusPayload);
  mqttModule.sendMqttMessageSilent("status", statusPayload);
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

  doc["uptime"] = millis();
  doc["freeheap_percent"] = heapPercent;
  doc["temp_internal"] = tempC;

  for (auto* collector : telemetryCollectors) {
    collector->getTelemetry(doc);
  }

  char payload[512];
  serializeJson(doc, payload);
  mqttModule.sendMqttMessageSilent("telemetry", payload);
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
