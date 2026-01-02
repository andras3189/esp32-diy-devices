// needed libraries
// - SevenSegmentTM1637 by Bram Harmsen
// - PubSubClient by Nick O'Leary
// - arduinojson by Benoit Blanchon

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <SevenSegmentTM1637.h>
#include "SevenSegmentExtended.h"

#include <SPIFFS.h>

// #include "secrets-network.h"
#include "secrets-network-iot.h"
#include "secrets-mqtt-server-prod.h"
#include "secrets-mqtt-client-prod-02.h"
// #include "secrets-mqtt-client-prod-03.h"
// #include "secrets-mqtt-client-prod-04.h"

const bool debug = true;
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
char timeTopic[50];
char timeZoneTopic[50];
char brightnessTopic[50];

// pins
// const int redLedPin = 4;
// const int yellowLedPin = 2;
// const int greenLedPin = 15;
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
// unsigned long greenLedLastOnTime = 0;
// bool greenLedState = false;
// const unsigned long greenLedKeepOnTime = 500;

// device status
unsigned long lastStatusUpdateMillis = 0;
unsigned long statusUpdateFrequency = 120000; // ms. adjust this to status update mqtt message frequency
uint32_t mqttErrorCount = 0;
uint32_t wifiErrorCount = 0;

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;
const unsigned long displayLoopInterval = 200;
unsigned long lastWifiLoop = 0;
unsigned long lastMqttLoop = 0;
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


WiFiClient espClient; // mqtt - no ssl
// WiFiClientSecure espClient; // mqtt + ssl
PubSubClient client(espClient);
// SevenSegmentTM1637 display(clockClk, clockDio);
SevenSegmentExtended display(clockClk, clockDio);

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

void setup() {
  Serial.begin(115200);
  delay(500);

  printDeviceData();

  // TM1637 setup
  display.begin();
  display.setBacklight(brightness);
  display.print("TIME");

  digitalWrite(2, LOW);

  // pin modes
  // pinMode(redLedPin, OUTPUT);
  // pinMode(yellowLedPin, OUTPUT);
  // pinMode(greenLedPin, OUTPUT);

  // for (int r = 0; r < rowCount; r++) {
  //   pinMode(rows[r], OUTPUT);
  //   digitalWrite(rows[r], HIGH);
  // }
  // for (int c = 0; c < columnCount; c++) {
  //   pinMode(cols[c], INPUT_PULLUP);
  // }

  // digitalWrite(redLedPin, 1);
  // digitalWrite(yellowLedPin, 1);
  // digitalWrite(greenLedPin, 0);

  // wifi
  connectToWifi();

  // mqtt
  setupMqttTopics();
  // espClient.setCACert(MQTT_CA_CERT);
  // espClient.setInsecure();
  client.setServer(mqtt_broker, mqtt_port);
  client.setKeepAlive(mqttKeepAliveSeconds);
  client.setCallback(mqttCallback);

  connectToMqttBroker();

  delay(500);

  sendStatusUpdate();
}

void setupMqttTopics() {
  snprintf(timeTopic, sizeof(timeTopic), "%s/command/time", mqtt_topic);
  snprintf(timeZoneTopic, sizeof(timeZoneTopic), "%s/command/timezone", mqtt_topic);
  snprintf(brightnessTopic, sizeof(brightnessTopic), "%s/command/brightness", mqtt_topic);
}

void loop() {
  // wifi connection check
  loopWifi();

  // mqtt connection loop + check
  loopMqtt();

  // inputs
  // loopButtons();

  // outputs
  // if (millis() - greenLedLastOnTime > greenLedKeepOnTime) {
  //   greenLedTurnOff();
  // }

  loopStatusUpdate();

  // display.print(0);
  delay(500); // TODO use displayUpdateInterval and not delay loop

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

void connectToWifi() {
  // digitalWrite(redLedPin, 1);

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
        // digitalWrite(redLedPin, 0);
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
      client.subscribe(timeTopic);
      client.subscribe(timeZoneTopic);
      client.subscribe(brightnessTopic);
      // digitalWrite(yellowLedPin, 0);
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
      // digitalWrite(yellowLedPin, 1);
      mqttErrorCount++;
      connectToMqttBroker();
    }
    lastMqttLoop = millis();
  }
  client.loop();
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
//       snprintf(topic, sizeof(topic), "%s/button_%d_%d", mqtt_topic, row, column);
//       sendMqttMessage(topic, newState ? "ON" : "OFF");
//     }
//   }
// }

void sendMqttMessage(const char* topic, const char* message) {
  if (!sendMqttMessages || client.publish(topic, message)) {
    Serial.print("Mqtt sent: ");
    Serial.print("topic: ");
    Serial.print(topic);
    Serial.print(" message: ");
    Serial.println(message);
    // greenLedTurnOn();
  } else {
    Serial.println("Failed to send message");
    // greenLedTurnOff();
    // digitalWrite(yellowLedPin, 1);
  }
}

void loopStatusUpdate() {
  if (millis() - lastStatusUpdateMillis > statusUpdateFrequency) {
    sendStatusUpdate();
    lastStatusUpdateMillis = millis();
  }
}

void sendStatusUpdate() {
  StaticJsonDocument<256> doc;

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

// void greenLedTurnOn() {
//   digitalWrite(greenLedPin, 1);
//   greenLedLastOnTime = millis();
//   greenLedState = true;
// }

// void greenLedTurnOff() {
//   digitalWrite(greenLedPin, 0);
//   greenLedState = false;
// }
