#include <Arduino.h>
#include <ArduinoJson.h>
#include <OneButton.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <SPIFFS.h> // TODO remove

#include <esp_system.h>

#if NEOPIXEL == 1
#include "MqttRgbLedEventListener.h"
#include "RgbLedModule.h"
#include "RgbLedMqttSubscriber.h"
#include "RgbLedStatusCollector.h"
#include <Adafruit_NeoPixel.h>
#endif

#include "ClockModule.h"
#include "ClockMqttSubscriber.h"
#include "ClockStatusCollector.h"
#include "MqttClockEventListener.h"
#include "MqttModule.h"
#include "MqttPhotoresistorEventListener.h"
#include "PhotoresistorConfig.h"
#include "PhotoresistorModule.h"
#include "PhotoresistorStatusCollector.h"
#include "Sht40Config.h"
#include "Sht40Module.h"
#include "Sht40StatusCollector.h"
#include "SystemTimeConfig.h"
#include "SystemTimeModule.h"
#include "SystemTimeStatusCollector.h"
#include "WifiModule.h"

#include "sdkconfig.h"

#if ESP_ID == 2
#include "secrets-mqtt-client-prod-02.h"
#elif ESP_ID == 3
#include "secrets-mqtt-client-prod-03.h"
#elif ESP_ID == 4
#include "secrets-mqtt-client-prod-04.h"
#elif ESP_ID == 5
#include "secrets-mqtt-client-prod-05.h"
#elif ESP_ID == 6
#include "secrets-mqtt-client-prod-06.h"
#endif
#include "secrets-mqtt-server-prod-ssl.h"
// #include "secrets-mqtt-server-prod.h"
// #include "secrets-network-iot.h"
#include "secrets-network.h"
#include "secrets-openai.h"

#ifndef GREEN_LED_PIN
#define GREEN_LED_PIN 0
#endif

#ifndef CLOCK_ENABLED
#define CLOCK_ENABLED 0
#endif

#ifndef CLOCK_CLK_PIN
#define CLOCK_CLK_PIN 0
#endif

#ifndef CLOCK_DIO_PIN
#define CLOCK_DIO_PIN 0
#endif

#ifndef SHT40_ENABLED
#define SHT40_ENABLED 0
#endif

#ifndef SHT40_SDA_PIN
#define SHT40_SDA_PIN 0
#endif

#ifndef SHT40_SCL_PIN
#define SHT40_SCL_PIN 0
#endif

#ifndef PHOTORESISTOR_ENABLED
#define PHOTORESISTOR_ENABLED 0
#endif

#ifndef PHOTORESISTOR_PIN
#define PHOTORESISTOR_PIN 0
#endif

#ifndef BUTTON_COUNT
#define BUTTON_COUNT 0
#endif

#ifndef AUDIO_DOUT_PIN
#define AUDIO_DOUT_PIN 0
#endif

#ifndef AUDIO_BCLK_PIN
#define AUDIO_BCLK_PIN 0
#endif

#ifndef AUDIO_LRC_PIN
#define AUDIO_LRC_PIN 0
#endif

#ifndef AUDIO_SD_PIN
#define AUDIO_SD_PIN 0
#endif

#ifndef DEBUG_RING_BUFFER
#define DEBUG_RING_BUFFER 0
#endif

#ifndef DEBUG_AUDIO
#define DEBUG_AUDIO 0
#endif

#include "AudioMqttSubscriber.h"
#include "AudioStatusCollector.h"
#include "MqttAudioEventListener.h"
#include "StandardAudioConfig.h"
#include "StandardAudioModule.h"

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
    .deactivated = false,
    .bufferSize = 512};
char generalCommandTopic[50];

// pins
// const int redLedPin = 4;
// const int yellowLedPin = 15;
const int greenLedPin = GREEN_LED_PIN;
const int clockClkPin = CLOCK_CLK_PIN;
const int clockDioPin = CLOCK_DIO_PIN;
const int sht40SdaPin = SHT40_SDA_PIN;
const int sht40SclPin = SHT40_SCL_PIN;
const int photoresistorPin = PHOTORESISTOR_PIN;

// buttons
const uint8_t buttonCount = BUTTON_COUNT;
#if BUTTON_COUNT > 0
const int buttonPins[buttonCount] = {BUTTON_PINS};
#else
const int buttonPins[0] = {};
#endif
OneButton buttons[buttonCount];

// leds
unsigned long greenLedLastOnTime = 0;
bool greenLedState = false;
const unsigned long greenLedKeepOnTime = 500;

// device status
unsigned long lastTelemetrySendMillis = 0;
unsigned long telemetrySendFrequency = 120000; // ms. adjust this to telemetry update mqtt message frequency

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;
const unsigned long clockLoopInterval = 500;
const unsigned long sht40LoopInterval = 5000;
const unsigned long photoresistorLoopInterval = 200;
const unsigned long volumeChangeDurationMs = 500;

esp_reset_reason_t lastResetReason;

// wifi module
WifiModule wifiModule(ssid, password, wifiLoopInterval);

// system time module
SystemTimeConfig systemTimeConfig{
    .ntpServer = "pool.ntp.org",
    .timeZone = "CET-1CEST,M3.5.0/2,M10.5.0/3"};
SystemTimeModule systemTimeModule(systemTimeConfig);
SystemTimeStatusCollector systemTimeStatusCollector(systemTimeModule);

// mqtt module
// WiFiClient espClient; // mqtt - no ssl
// MqttModule mqttModule(mqttConfig, espClient, mqttLoopInterval);
WiFiClientSecure espClientSsl; // mqtt + ssl
MqttModule mqttModule(mqttConfig, espClientSsl, mqttLoopInterval);

// clock module
ClockConfig clockConfig{
    .clkPin = clockClkPin,
    .dioPin = clockDioPin,
    .loopInterval = clockLoopInterval};
ClockModule clockModule(clockConfig);
ClockMqttSubscriber clockMqttSubscriber(mqttModule, clockModule, MQTT_TOPIC);
ClockStatusCollector clockStatusCollector(clockModule);
MqttClockEventListener mqttClockEventListener(mqttModule, clockStatusCollector);

// sht40 module
Sht40Config sht40Config{
    .sdaPin = sht40SdaPin,
    .sclPin = sht40SclPin,
    .loopInterval = sht40LoopInterval,
    .printToSerial = false};
Sht40Module sht40Module(sht40Config);
Sht40StatusCollector sht40StatusCollector(sht40Module);

// photoresistor module
PhotoresistorConfig photoresistorConfig{
    .inputPin = photoresistorPin,
    .loopInterval = photoresistorLoopInterval,
    .minDebounceMs = 600,
    .maxDebounceMs = 2000,
    .changeThreshold = 300,
    .eventListenerCallDebounceMs = 1000,
    .printToSerial = false};
PhotoresistorModule photoresistorModule(photoresistorConfig);
PhotoresistorStatusCollector photoresistorStatusCollector(photoresistorModule);
MqttPhotoresistorEventListener mqttPhotoresistorEventListener(mqttModule, photoresistorStatusCollector);

// audio module
StandardAudioConfig audioConfig{
    .doutPin = AUDIO_DOUT_PIN,
    .bclkPin = AUDIO_BCLK_PIN,
    .lrcPin = AUDIO_LRC_PIN,
    .sdPin = AUDIO_SD_PIN,
    .volumeChangeDurationMs = volumeChangeDurationMs};
StandardAudioModule audioModule(audioConfig);
AudioMqttSubscriber commonAudioMqttSubscriber(mqttModule, audioModule, COMMON_MQTT_TOPIC);
AudioMqttSubscriber audioMqttSubscriber(mqttModule, audioModule, MQTT_TOPIC);
AudioStatusCollector audioStatusCollector(audioModule);
MqttAudioEventListener audioEventListener(mqttModule, audioStatusCollector);

#if NEOPIXEL == 1
RgbLedModule onBoardRgbLedModule(1, 48, "rgbLed");
RgbLedMqttSubscriber onBoardRgbLedMqttSubsriber(mqttModule, onBoardRgbLedModule, MQTT_TOPIC);
RgbLedStatusCollector onBoardRgbLedStatusCollector(onBoardRgbLedModule);
MqttRgbLedEventListener onBoardRgbLedEventListener(mqttModule, onBoardRgbLedStatusCollector);
#endif

// function definitions
void printDeviceData();
void aquireMacAddress();
void setupMqttTopics();
void sendTelemetry();
void loopTelemetry();
void mqttCallback(char*, byte*, unsigned int);
void sendStatusUpdate();
void wifiConnectionCallback(WifiModule::ConnectionResult);
void mqttConnectionCallback(MqttModule::ConnectionResult);
void mqttMessageSendCallback(bool);
void updateErrorDisplay();
void greenLedTurnOn();
void greenLedTurnOff();
// void testUpdateErrorMessage();
void attachButtonHandlers();
static void handleClick(int);
static void handleDoubleClick(int);
static void handleLongPressStart(int);
const char* resetReasonToStr(esp_reset_reason_t reason);
void checkMenuconfigSettings();

void setup() {
  lastResetReason = esp_reset_reason();

  Serial.begin(115200);
  delay(100);
  printDeviceData();
  // aquireMacAddress();
  checkMenuconfigSettings();

#if NEOPIXEL == 1
  // neopixel
  onBoardRgbLedModule.setup();
#endif

  // display
#if CLOCK_ENABLED == 1
  clockModule.setup();
  clockModule.setText("0000", true);
#endif
  // pin modes
  // pinMode(redLedPin, OUTPUT);
  // pinMode(yellowLedPin, OUTPUT);
  pinMode(greenLedPin, OUTPUT);

  for (int index = 0; index < buttonCount; index++) {
    pinMode(buttonPins[index], INPUT_PULLUP);
  }

  // digitalWrite(redLedPin, 1);
  // digitalWrite(yellowLedPin, 1);
  digitalWrite(greenLedPin, 0);

  wifiModule.setConnectionCallback(wifiConnectionCallback);

  // wifi
#if CLOCK_ENABLED == 1
  clockModule.setText("WIFI", true);
#endif
#if NEOPIXEL == 1
  onBoardRgbLedModule.setOfflineColor(0, 255, 0, 0);
#endif
  wifiModule.connectToWifi();

  // system time
#if CLOCK_ENABLED == 1
  clockModule.setText("NTP ", true);
#endif
#if NEOPIXEL == 1
  onBoardRgbLedModule.setOfflineColor(0, 0, 0, 255);
#endif
  systemTimeModule.setup(wifiModule);

  // mqtt
#if CLOCK_ENABLED == 1
  clockModule.setText("MQTT", true);
#endif
#if NEOPIXEL == 1
  onBoardRgbLedModule.setOfflineColor(0, 255, 255, 0);
#endif
  espClientSsl.setCACert(MQTT_CA_CERT);
  // espClientSsl.setInsecure(); // when MQTT_BROKER is an ip, only works with insecure
  mqttModule.setup();
  setupMqttTopics();

#if NEOPIXEL == 1
  onBoardRgbLedModule.setOfflineColor(0, 0, 0, 0);
#endif

  mqttModule.setConnectionCallback(mqttConnectionCallback);
  mqttModule.setMessageSendCallback(mqttMessageSendCallback);
  mqttModule.setMqttCallback(mqttCallback);

  mqttModule.connectToMqttBroker(wifiModule);
#if CLOCK_ENABLED == 1
  clockModule.setText("8888", true);

  // display
  clockModule.setEventListener(&mqttClockEventListener);

  // photoresistor
  photoresistorModule.setEventListener(&mqttPhotoresistorEventListener);

  // sht40
  sht40Module.setup();
#endif

#if NEOPIXEL == 1
  // neopixel
  onBoardRgbLedModule.setEventListener(&onBoardRgbLedEventListener);
#endif

  // audio
  audioModule.setup();
  audioModule.setEventListener(&audioEventListener);

  // buttons
  for (int i = 0; i < buttonCount; i++) {
    buttons[i].setup(buttonPins[i], INPUT_PULLUP, true);
    // buttons[i].setClickMs(200);
  }
  attachButtonHandlers();

  delay(200);

  // display
  sendStatusUpdate();
  sendTelemetry();

#if CLOCK_ENABLED == 1
  clockModule.setText("");
#endif
}

void loop() {
  // wifi connection check
  wifiModule.loopWifi();

  // mqtt connection loop + check
  mqttModule.loopMqtt(wifiModule);

#if CLOCK_ENABLED == 1
  // clock
  clockModule.loop();
#endif

#if SHT40_ENABLED == 1
  // sht40
  sht40Module.loop();
#endif

#if PHOTORESISTOR_ENABLED == 1
  // photoresistor
  photoresistorModule.loop();
#endif

  // audio
  audioModule.loop();
  audioEventListener.loop();

  // inputs
  for (int i = 0; i < buttonCount; i++) {
    buttons[i].tick();
  }

#if NEOPIXEL == 1
  onBoardRgbLedModule.loop();
  onBoardRgbLedEventListener.loop();
#endif

  // outputs
  if (millis() - greenLedLastOnTime > greenLedKeepOnTime) {
    greenLedTurnOff();
  }

  loopTelemetry();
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
  updateErrorDisplay();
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
  updateErrorDisplay();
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

void setupMqttTopics() {
#if CLOCK_ENABLED == 1
  // clock topics
  const char** clockTopics;
  size_t clockTopicCount;
  clockMqttSubscriber.getTopics(&clockTopics, &clockTopicCount);
  mqttModule.addTopics(clockTopics, clockTopicCount);
#endif

  // common audio topics
  const char** commonAudioTopics;
  size_t commonAudioTopicCount;
  commonAudioMqttSubscriber.getTopics(&commonAudioTopics, &commonAudioTopicCount);
  mqttModule.addTopics(commonAudioTopics, commonAudioTopicCount);

  // audio topics
  const char** audioTopics;
  size_t audioTopicCount;
  audioMqttSubscriber.getTopics(&audioTopics, &audioTopicCount);
  mqttModule.addTopics(audioTopics, audioTopicCount);

#if NEOPIXEL == 1
  const char** onBoardRgbLedTopics;
  size_t onBoardRgbLedTopicCount;
  onBoardRgbLedMqttSubsriber.getTopics(&onBoardRgbLedTopics, &onBoardRgbLedTopicCount);
  mqttModule.addTopics(onBoardRgbLedTopics, onBoardRgbLedTopicCount);
#endif

  // general topics
  static const char* generalTopics[1];
  snprintf(generalCommandTopic, sizeof(generalCommandTopic), "%s/%s", MQTT_TOPIC, "command");
  generalTopics[0] = generalCommandTopic;

  mqttModule.addTopics(generalTopics, 1);
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
#if CLOCK_ENABLED == 1
  clockMqttSubscriber.mqttCallback(topic, payload, length);
#endif
#if NEOPIXEL == 1
  onBoardRgbLedMqttSubsriber.mqttCallback(topic, payload, length);
#endif
  commonAudioMqttSubscriber.mqttCallback(topic, payload, length);
  audioMqttSubscriber.mqttCallback(topic, payload, length);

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

#if CLOCK_ENABLED == 1
  clockStatusCollector.getStatus(doc);
#endif
#if SHT40_ENABLED == 1
  sht40StatusCollector.getStatus(doc);
#endif
  systemTimeStatusCollector.getStatus(doc);
#if PHOTORESISTOR_ENABLED == 1
  photoresistorStatusCollector.getStatus(doc);
#endif
  audioStatusCollector.getStatus(doc);

#if NEOPIXEL == 1
  onBoardRgbLedStatusCollector.getStatus(doc);
#endif

  doc["esp"]["lastResetReason"] = resetReasonToStr(lastResetReason);

  char statusPayload[512];
  serializeJson(doc, statusPayload);
  mqttModule.sendMqttMessageSilent("status", statusPayload);
}

void updateErrorDisplay() {
  if (!wifiModule.isConnected()) {
#if CLOCK_ENABLED == 1
    clockModule.setText("WIFI", true);
#endif
#if NEOPIXEL == 1
    onBoardRgbLedModule.setOfflineColor(0, 255, 0, 0);
#endif
  } else if (!mqttModule.isConnected()) {
#if CLOCK_ENABLED == 1
    clockModule.setText("MQTT", true);
#endif
#if NEOPIXEL == 1
    onBoardRgbLedModule.setOfflineColor(0, 255, 255, 0);
#endif
  } else {
#if NEOPIXEL == 1
    onBoardRgbLedModule.setOfflineColor(0, 0, 0, 0);
#endif
#if CLOCK_ENABLED == 1
    clockModule.setText("");
#endif
  }
}

void attachButtonHandlers() {
#if BUTTON_COUNT > 0
  buttons[0].attachClick([]() {
    handleClick(0);
  });
  buttons[0].attachDoubleClick([]() {
    handleDoubleClick(0);
  });
  buttons[0].attachLongPressStart([]() {
    handleLongPressStart(0);
  });
#endif

#if BUTTON_COUNT > 1
  buttons[1].attachClick([]() {
    handleClick(1);
  });
  buttons[1].attachDoubleClick([]() {
    handleDoubleClick(1);
  });
  buttons[1].attachLongPressStart([]() {
    handleLongPressStart(1);
  });
#endif

#if BUTTON_COUNT > 0
  buttons[2].attachClick([]() {
    handleClick(2);
  });
  buttons[2].attachDoubleClick([]() {
    handleDoubleClick(2);
  });
  buttons[2].attachLongPressStart([]() {
    handleLongPressStart(2);
  });
#endif

#if BUTTON_COUNT > 0
  buttons[3].attachClick([]() {
    handleClick(3);
  });
  buttons[3].attachDoubleClick([]() {
    handleDoubleClick(3);
  });
  buttons[3].attachLongPressStart([]() {
    handleLongPressStart(3);
  });
#endif

#if BUTTON_COUNT > 0
  buttons[4].attachClick([]() {
    handleClick(4);
  });
  buttons[4].attachDoubleClick([]() {
    handleDoubleClick(4);
  });
  buttons[4].attachLongPressStart([]() {
    handleLongPressStart(4);
  });
#endif
}

static void handleClick(int index) {
  Serial.printf("Clicked %d\n", index);
  char topic[50];
  snprintf(topic, sizeof(topic), "status/button_%d", index);
  mqttModule.sendMqttMessage(topic, "click");

  // TODO replace buttons for audio with mqtt
  if (index == 0) {
    // audioModule.playFile("/PourCoffee02.wav");
    // audioModule.playFile("/CTU24D.MP3");
    // audioModule.playFile("/oldphone.wav");
    // audioModule.playFile("/final_duel.wav");
    // audioModule.playHost("http://192.168.1.7:38080/final_duel_sd.wav");
    // audioModule.playHost("http://192.168.1.7:38080/final_duel.wav");
    audioModule.playHost("http://192.168.1.7:38080/launch.wav", -1);

    // audioModule.playHost("https://dl.espressif.com/dl/audio/ff-16b-2c-44100hz.mp3");
    // audioModule.playHost("https://dl.espressif.com/dl/audio/gs-16b-1c-44100hz.wav");
    // audioModule.playSpeech("Teszt hang", "hu");
    // audioModule.playSpeech2(OPENAI_API_KEY, "Teszt hang", "hu");
  }
  if (index == 1) {
    audioModule.pause();
  }
  if (index == 2) {
    audioModule.stop();
  }
  if (index == 3) {
    audioModule.decreaseVolume(-1);
  }
  if (index == 4) {
    audioModule.increaseVolume(-1);
  }

  /*if (index == 0) {
    testFlag1 = !testFlag1;
    testUpdateErrorMessage();
  } else if (index == 1) {
    testFlag2 = !testFlag2;
    testUpdateErrorMessage();
  }*/
}

static void handleDoubleClick(int index) {
  Serial.printf("Double clicked %d\n", index);
  char topic[50];
  snprintf(topic, sizeof(topic), "status/button_%d", index);
  mqttModule.sendMqttMessage(topic, "doubleClick");

  // TODO replace buttons for audio with mqtt
  if (index == 3) {
    audioModule.setVolume(audioModule.getVolume(-1) - 5, -1);
  }
  if (index == 4) {
    audioModule.setVolume(audioModule.getVolume(-1) + 5, -1);
  }
}

static void handleLongPressStart(int index) {
  Serial.printf("Long press start %d\n", index);
  char topic[50];
  snprintf(topic, sizeof(topic), "status/button_%d", index);
  mqttModule.sendMqttMessage(topic, "longPressStart");

  if (index == 4) {
    Serial.println("Restarting device");
    ESP.restart();
  }
}

// void testUpdateErrorMessage() {
//   if (!testFlag1) {
//     clockModule.setText("WIFI");
//   } else if (!testFlag2) {
//     clockModule.setText("MQTT");
//   } else {
//     clockModule.setText("");
//   }
// }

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

  doc["name"] = MQTT_TOPIC;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = millis();
  doc["freeheap_percent"] = heapPercent;
  doc["mqtt_errors"] = mqttModule.getMqttErrorCount();
  doc["wifi_errors"] = wifiModule.getWifiErrorCount();
  doc["audio_buf_errors"] = audioModule.getBufferReadErrorCount();
  doc["sht40_errors"] = sht40Module.getErrorCount();
  doc["temp_internal"] = tempC;

  char payload[512];
  serializeJson(doc, payload);
  mqttModule.sendMqttMessageSilent("telemetry", payload);
}

void printDeviceData() {
  Serial.println("=== General ===");
  Serial.printf("Chip cores %u\n", ESP.getChipCores());
  Serial.printf("Chip model %s\n", ESP.getChipModel());
  Serial.printf("Chip revision %u\n", ESP.getChipRevision());
  Serial.printf("Cpu freq %u MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("Cycle count %u\n", ESP.getCycleCount());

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

void aquireMacAddress() {
  WiFi.mode(WIFI_STA);
  delay(100);
  String mac = WiFi.macAddress();
  Serial.println("mac = " + mac);
  delay(60000);
  ESP.restart();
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

void checkMenuconfigSettings() {
  Serial.println("--- Menuconfig settings ---");

#ifdef CONFIG_ESP_BROWNOUT_DET
  Serial.printf("Brownout flag: %d\n", CONFIG_ESP_BROWNOUT_DET);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL
  Serial.printf("Brownout level setting: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_7
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_7: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_7);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_6
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_6: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_6);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_5
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_5: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_5);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_4
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_4: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_4);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_3
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_3: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_3);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_2
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_2: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_2);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_1
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_1: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_1);
#endif

#ifdef CONFIG_ESP_BROWNOUT_DET_LVL_SEL_0
  Serial.printf("CONFIG_ESP_BROWNOUT_DET_LVL_SEL_0: %d\n", CONFIG_ESP_BROWNOUT_DET_LVL_SEL_0);
#endif

#ifdef CONFIG_ESP_INT_WDT_TIMEOUT_MS
  Serial.printf("Interrupt WDT timeout: %d ms\n", CONFIG_ESP_INT_WDT_TIMEOUT_MS);
#endif
}
