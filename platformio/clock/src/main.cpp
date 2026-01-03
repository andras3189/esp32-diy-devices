#include <Arduino.h>
#include <ArduinoJson.h>
#include <SevenSegmentTM1637.h>
#include <SevenSegmentExtended.h>
#include <SevenSegmentAsciiMap.h>
#include <SevenSegmentFun.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <SPIFFS.h> // TODO remove

#include "WifiModule.h"
#include "MqttModule.h"

// #include "secrets-network.h"
#include "secrets-network-iot.h"
#include "secrets-mqtt-server-prod.h"
// #include "secrets-mqtt-server-prod-ssl.h"
#include "secrets-mqtt-client-prod-02.h"
// #include "secrets-mqtt-client-prod-03.h"
// #include "secrets-mqtt-client-prod-04.h"

const bool debug = true;
// const bool sendOffEvent = false;

// wifi
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

// mqtt
MqttConfig mqttConfig{
  .broker = MQTT_BROKER,
  .port = MQTT_PORT,
  .baseTopic = MQTT_TOPIC,
  .clientId = MQTT_CLIENT_ID,
  .user = MQTT_USER,
  .password = MQTT_PASSWORD,
  .keepAliveSeconds = 30,
  .deactivated = true
};
constexpr size_t MAX_MQTT_TOPICS = 20; // change this when subscribing to new topics in setupMqttTopics
const char* topics[MAX_MQTT_TOPICS];
size_t topicCount = 0;
char timeTopic[50];
char timeZoneTopic[50];
char brightnessTopic[50];

// pins
// const int redLedPin = 4;
// const int yellowLedPin = 15;
const int greenLedPin = 2;
const int clockClk = 18;
const int clockDio = 19;

// buttons
// const int rowCount = 1;
// const int columnCount = 4;
// bool buttonStates[1][4] = {
//   {false, false, false, false}
// };
// unsigned long nextButtonOffTime[1][4] = {
//   {0, 0, 0, 0}
// };
// bool nextButtonOffTimeSet[1][4] = {
//   {false, false, false, false}
// };
// const unsigned long buttonDebounceMillis = 200;

// leds
unsigned long greenLedLastOnTime = 0;
bool greenLedState = false;
const unsigned long greenLedKeepOnTime = 500;

// device status
unsigned long lastStatusUpdateMillis = 0;
unsigned long statusUpdateFrequency = 120000; // ms. adjust this to status update mqtt message frequency

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;
const unsigned long displayLoopInterval = 200;
unsigned long lastDisplayLoop = 0;

// time
int hour = 0;
int minute = 0;
int second = 0;
unsigned long lastTimeUpdateFromServer = 0;
int hourFromServer = 0;
int minuteFromServer = 0;
int secondFromServer = 0;
int timeZoneOffsetFromServer = 0;

// display
uint8_t brightness = 50;  // percentage
bool brightnessReceivedFromServer = false;


// SevenSegmentTM1637 display(clockClk, clockDio);
SevenSegmentExtended display(clockClk, clockDio);

// wifi module
WifiModule wifiModule(ssid, password, wifiLoopInterval);

// mqtt module
WiFiClient espClient; // mqtt - no ssl
MqttModule mqttModule(mqttConfig, espClient, mqttLoopInterval);
// WiFiClientSecure espClientSsl; // mqtt + ssl
// MqttModule mqttModule(mqttConfig, espClientSsl, mqttLoopInterval);

// function definitions
void printDeviceData();
void setupMqttTopics();
void sendStatusUpdate();
void loopStatusUpdate();
void mqttCallback(char*, byte*, unsigned int);
void wifiConnectionCallback(WifiModule::ConnectionResult);
void mqttConnectionCallback(MqttModule::ConnectionResult);
void mqttMessageSendCallback(bool);
void greenLedTurnOn();
void greenLedTurnOff();

void setup() {
  Serial.begin(115200);
  delay(100);

  printDeviceData();

  // display
  display.begin();
  display.setBacklight(brightness);
  display.print("----");

  digitalWrite(2, LOW);

  // pin modes
  // pinMode(redLedPin, OUTPUT);
  // pinMode(yellowLedPin, OUTPUT);
  pinMode(greenLedPin, OUTPUT);

  // for (int r = 0; r < rowCount; r++) {
  //   pinMode(rows[r], OUTPUT);
  //   digitalWrite(rows[r], HIGH);
  // }
  // for (int c = 0; c < columnCount; c++) {
  //   pinMode(cols[c], INPUT_PULLUP);
  // }

  // digitalWrite(redLedPin, 1);
  // digitalWrite(yellowLedPin, 1);
  digitalWrite(greenLedPin, 0);

  wifiModule.setConnectionCallback(wifiConnectionCallback);

  // wifi
  wifiModule.connectToWifi();

  // mqtt
  // espClientSsl.setCACert(MQTT_CA_CERT);
  // espClientSsl.setInsecure();
  setupMqttTopics();
  mqttModule.setup();
  mqttModule.setTopics(topics, topicCount);
  mqttModule.setConnectionCallback(mqttConnectionCallback);
  mqttModule.setMessageSendCallback(mqttMessageSendCallback);
  mqttModule.setMqttCallback(mqttCallback);

  mqttModule.connectToMqttBroker(wifiModule);

  delay(200);

  sendStatusUpdate();
}

void setupMqttTopics() {
  mqttModule.getMqttTopic(timeTopic, sizeof(timeTopic), "command/time");
  mqttModule.getMqttTopic(timeZoneTopic, sizeof(timeZoneTopic), "command/timezone");
  mqttModule.getMqttTopic(brightnessTopic, sizeof(brightnessTopic), "command/brightness");

  topics[topicCount++] = timeTopic;
  topics[topicCount++] = timeZoneTopic;
  topics[topicCount++] = brightnessTopic;
}

void loop() {
  // wifi connection check
  wifiModule.loopWifi();

  // mqtt connection loop + check
  mqttModule.loopMqtt(wifiModule);

  // inputs
  // loopButtons();

  // outputs
  if (millis() - greenLedLastOnTime > greenLedKeepOnTime) {
    greenLedTurnOff();
  }

  loopStatusUpdate();

  unsigned long now = millis();
  if (now - lastDisplayLoop > displayLoopInterval) {
    unsigned long elapsedMs = now - lastTimeUpdateFromServer;

    unsigned long elapsedSec = elapsedMs / 1000;

    unsigned long totalSeconds = hourFromServer * 3600UL + minuteFromServer * 60UL + secondFromServer + elapsedSec + timeZoneOffsetFromServer;

    hour = (totalSeconds / 3600) % 24;
    minute = (totalSeconds / 60) % 60;
    second = totalSeconds % 60;
    display.printTime(hour, minute, false);
    // display.printTime(minute, second, false);
    lastDisplayLoop = now;

    if (brightnessReceivedFromServer) {
      display.setBacklight(brightness);
      brightnessReceivedFromServer = false;
    }
  }
}

void wifiConnectionCallback(WifiModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
    case WifiModule::ConnectionResult::CONNECTED:
      Serial.println("red off");
      break;
    case WifiModule::ConnectionResult::NOT_CONNECTED:
      Serial.println("red on");
      break;
  }
}

void mqttConnectionCallback(MqttModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
    case MqttModule::ConnectionResult::CONNECTED:
      Serial.println("yellow off");
      break;
    case MqttModule::ConnectionResult::NOT_CONNECTED:
      Serial.println("yellow on");
      break;
  }
}

void mqttMessageSendCallback(bool success) {
  if (success) {
    greenLedTurnOn();
    Serial.println("green on");
  } else {
    // digitalWrite(yellowLedPin, 1);
    greenLedTurnOff();
    Serial.println("yellow on");
    Serial.println("green off");
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, timeTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 3) {
      unsigned long timestampFromServer = msg.toInt();
      // TODO check if server should send millis or seconds and divide by 1000 if millis
      hourFromServer = (timestampFromServer / 3600) % 24;
      minuteFromServer = (timestampFromServer / 60) % 60;
      secondFromServer = (timestampFromServer) % 60;
      lastTimeUpdateFromServer = millis();
      Serial.printf("Received time from server %d:%d:%d\n", hourFromServer, minuteFromServer, secondFromServer);
    }
  } else if (strcmp(topic, timeZoneTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 0) {
      unsigned long timeZoneFromServer = msg.toInt();
      // TODO check if server should send millis or seconds and divide by 1000 if millis
      timeZoneOffsetFromServer = timeZoneFromServer;
      Serial.printf("Received timezone offset from server %d\n", timeZoneOffsetFromServer);
    }
  } else if (strcmp(topic, brightnessTopic) == 0) {
    payload[length] = '\0';
    String msg = (char*)payload;
    if (msg.length() > 0) {
      brightness = msg.toInt();
      brightnessReceivedFromServer = true;
      Serial.printf("Received brightness from server %d\n", brightness);
    }
  }
}

// void loopButtons() {
//   unsigned long now = millis();

//   for (int row = 0; row < rowCount; row++) {

//     digitalWrite(rows[row], LOW);

//     for (int column = 0; column < columnCount; column++) {
//       bool buttonPressed = !digitalRead(cols[column]);

//       if (buttonPressed) {
//         if (!nextButtonOffTimeSet[row][column]) {
//           if (!buttonStates[row][column]) {
//             buttonStateChanged(row, column, true);
//           }
//         }
//       } else {
//         if (!nextButtonOffTimeSet[row][column]) {
//           if (buttonStates[row][column]) {
//             nextButtonOffTime[row][column] = now + buttonDebounceMillis;
//             nextButtonOffTimeSet[row][column] = true;
//           }
//         }
//       }

//       if (nextButtonOffTimeSet[row][column] && now > nextButtonOffTime[row][column]) {
//         nextButtonOffTimeSet[row][column] = false;
//         nextButtonOffTime[row][column] = 0;
//         if (!buttonPressed) {
//           buttonStateChanged(row, column, false);
//         }
//       }
//     }
//     digitalWrite(rows[row], HIGH);
//   }
// }

// void buttonStateChanged(int row, int column, bool newState) {
//   buttonStates[row][column] = newState;
//   if (debug) {
//     Serial.printf("%d - button at row %d col %d changed to: %s\n", millis(), row, column, newState ? "ON" : "OFF");
//   }
//   if (newState || sendOffEvent) {
//     if (row == 3 and column == 3) {
//       ESP.restart();
//     } else {
//       char topic[50];
//       snprintf(topic, sizeof(topic), "button_%d_%d", row, column);
//       sendMqttMessage(topic, newState ? "ON" : "OFF");
//     }
//   }
// }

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

  doc["name"] = MQTT_TOPIC;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = millis();
  doc["freeheap_percent"] = heapPercent;
  doc["mqtt_errors"] = mqttModule.getMqttErrorCount();
  doc["wifi_errors"] = wifiModule.getWifiErrorCount();
  doc["temp_internal"] = tempC;

  char payload[256];
  serializeJson(doc, payload);
  mqttModule.sendMqttMessageSilent("status", payload);
}

void printDeviceData() {
  Serial.println("=== FLASH ===");
  Serial.printf("Flash: %u\n", ESP.getFlashChipSize());
  Serial.printf("Sketch: %u\n", ESP.getSketchSize());
  Serial.printf("Free sketch: %u\n", ESP.getFreeSketchSpace());

  Serial.println("=== RAM ===");
  Serial.printf("Heap total: %u\n", ESP.getHeapSize());
  Serial.printf("Heap free: %u\n", ESP.getFreeHeap());
  Serial.printf("Heap min free: %u\n", ESP.getMinFreeHeap());

  Serial.println("=== PSRAM ===");
  if (psramFound()) {
    Serial.printf("PSRAM total: %u\n", ESP.getPsramSize());
    Serial.printf("PSRAM free: %u\n", ESP.getFreePsram());
  } else {
    Serial.println("No PSRAM");
  }

  Serial.println("=== SPIFFS ===");
  if (SPIFFS.begin()) {
    Serial.printf("Total: %u\n", SPIFFS.totalBytes());
    Serial.printf("Used: %u\n", SPIFFS.usedBytes());
  }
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
