#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <RotaryEncoder.h>
#include <ArduinoJson.h>

#include <esp_system.h>

#include "log/EspLogBuffer.h"
#include "log/EspLogger.h"
#include "log/LogLevelSetting.h"
#include "preferences/EspPreferencesStorage.h"
#include "ota/OtaAppValidator.h"
#include "time/EspTimeProvider.h"
#include "Esp32SystemTimeModule.h"
#include "SystemTimeStatusCollector.h"
#include "MqttModule.h"
#include "MqttTelemetryCollector.h"
#include "WifiModule.h"
#include "WifiTelemetryCollector.h"
#include "FactoryResetModule.h"
#include "AuthSettingsSection.h"
#include "http/BasicAuthenticator.h"
#include "MqttSettingsSection.h"
#include "NtpInfoSection.h"
#include "NtpSettingsSection.h"
#include "SettingsModule.h"
#include "SystemInfoSection.h"
#include "WifiInfoSection.h"
#include "WifiSettingsSection.h"
#include "GeneralStatusCollector.h"
#include "GeneralTelemetryCollector.h"
#include "GeneralModule.h"
#include "GeneralMqttSubscriber.h"
#include "MqttGeneralEventListener.h"

#ifndef DEBUG_BUTTONS
#define DEBUG_BUTTONS 0
#endif

#ifndef DEBUG_ENCODERS
#define DEBUG_ENCODERS 0
#endif

const bool sendOffEvent = false;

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
unsigned long encoderChangeDelay[4] = {250, 150, 150, 150};       // 250 for yeelight, 25 for led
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
    {false, false, false, false}};
unsigned long buttonOffStartTime[4][4] = {
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0}};
bool buttonOffTimeSet[4][4] = {
    {false, false, false, false},
    {false, false, false, false},
    {false, false, false, false},
    {false, false, false, false}};
const unsigned long buttonDebounceMillis = 200;

// leds
unsigned long greenLedLastOnTime = 0;
bool greenLedState = false;
const unsigned long greenLedKeepOnTime = 500;

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;

RotaryEncoder* encoders[4] = {nullptr, nullptr, nullptr, nullptr};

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

// esp32-hal
EspTimeProvider timeProvider;
EspLogBuffer logBuffer;
// Own preferences instance: the level is saved from the web server task
EspPreferencesStorage logLevelPreferences;
LogLevelSetting logLevelSetting(logLevelPreferences);
EspLogger logger(logBuffer, logLevelSetting);
EspPreferencesStorage preferencesStorage;

// wifi module
WifiModule wifiModule(wifiLoopInterval, logger);
WifiTelemetryCollector wifiTelemetryCollector(wifiModule);

// system time module
Esp32SystemTimeModule systemTimeModule(preferencesStorage, timeProvider, logger);
SystemTimeStatusCollector systemTimeStatusCollector(systemTimeModule);

// mqtt module
WiFiClient espClient;          // mqtt - no ssl
WiFiClientSecure espClientSsl; // mqtt + ssl
MqttModule mqttModule(mqttLoopInterval, logger);
MqttTelemetryCollector mqttTelemetryCollector(mqttModule);

// factory reset module
FactoryResetModule factoryResetModule(greenLedPin, 10000, logger);

// settings module
WifiSettingsSection wifiSettingsSection;
MqttSettingsSection mqttSettingsSection;
NtpSettingsSection ntpSettingsSection;
AuthSettingsSection authSettingsSection;
SettingsSection* settingsSections[] = {
    &wifiSettingsSection,
    &mqttSettingsSection,
    &ntpSettingsSection,
    &authSettingsSection,
};
SystemInfoSection systemInfoSection;
WifiInfoSection wifiInfoSection;
NtpInfoSection ntpInfoSection(systemTimeModule);
InfoSection* infoSections[] = {
    &systemInfoSection,
    &wifiInfoSection,
    &ntpInfoSection,
};
BasicAuthenticator basicAuthenticator;
SettingsModule settingsModule(
    factoryResetModule,
    logger,
    logBuffer,
    logLevelSetting,
    settingsSections, std::size(settingsSections),
    infoSections, std::size(infoSections),
    &basicAuthenticator);

GeneralConfig generalConfig{
    .telemetrySendFrequency = 120000 // ms
};
GeneralModule generalModule(generalConfig, logger);
GeneralStatusCollector generalStatusCollector;
GeneralTelemetryCollector generalTelemetryCollector;

// collector lists
StatusCollector* statusCollectors[] = {
    &systemTimeStatusCollector,
    &generalStatusCollector,
};

TelemetryCollector* telemetryCollectors[] = {
    &generalTelemetryCollector,
    &mqttTelemetryCollector,
    &wifiTelemetryCollector,
};

// general module
MqttGeneralEventListener mqttGeneralEventListener(
    mqttModule,
    statusCollectors, std::size(statusCollectors),
    telemetryCollectors, std::size(telemetryCollectors));
GeneralMqttSubscriber generalMqttSubscriber(mqttModule, generalModule);

// function definitions
OtaAppValidator otaAppValidator(logger);

// OTA rollback: keep a freshly OTA-installed firmware in "pending verify" state until otaAppValidator confirms it.
// Without this override Arduino marks every new firmware valid right at boot.
extern "C" bool verifyRollbackLater() {
  return true;
}

void setupMqttTopics();
void mqttCallback(char*, byte*, unsigned int);
void wifiConnectionCallback(WifiModule::ConnectionResult);
void mqttConnectionCallback(MqttModule::ConnectionResult);
void mqttMessageSendCallback(bool);
void loopEncoders();
void loopButtons();
void greenLedTurnOn();
void greenLedTurnOff();
void buttonStateChanged(int, int, bool);

void setupLogBuffer();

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

  setupLogBuffer();
  otaAppValidator.setup();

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

  // general module
  generalModule.setup();
  generalModule.setEventListener(&mqttGeneralEventListener);
  generalStatusCollector.setResetReason(esp_reset_reason());

  delay(200);
}

// Allocates the log buffer shown on the settings web page; messages logged before it are only on Serial
void setupLogBuffer() {
  logLevelSetting.load();
  if (!logBuffer.begin()) {
    logger.error("Log buffer allocation failed (%u bytes, %s), the web log is empty",
                 static_cast<unsigned>(EspLogBuffer::STORAGE_SIZE), EspLogBuffer::STORAGE_NAME);
    return;
  }
  logger.info("Log buffer: %u bytes in %s, %u lines, level %s", static_cast<unsigned>(EspLogBuffer::STORAGE_SIZE),
              EspLogBuffer::STORAGE_NAME, static_cast<unsigned>(EspLogBuffer::STORAGE_SIZE / LogBuffer::SLOT_SIZE),
              Logger::getLevelName(logLevelSetting.get()));
}

void loop() {
  // OTA rollback: confirm a new firmware once it has run for a while with a working settings page
  otaAppValidator.loop(settingsModule.isServerRunning());

  // wifi connection check
  wifiModule.loop();

  // system time
  systemTimeModule.loop(wifiModule.isAPMode());

  // mqtt connection loop + check
  mqttModule.loopMqtt(wifiModule.isAPMode());

  // general module
  generalModule.loop(mqttModule.isConnected());

  // inputs
  loopEncoders();
  loopButtons();

  // outputs
  if (millis() - greenLedLastOnTime > greenLedKeepOnTime) {
    greenLedTurnOff();
  }
}

void loopEncoders() {
  unsigned long now = millis();

  for (int i = 0; i < rotaryEncoderCount; i++) {
    encoders[i]->tick();

    int newPos = encoders[i]->getPosition();
    if (newPos != lastEncoderValue[i]) {
#if DEBUG_ENCODERS == 1
      logger.debug("Encoder %d position: %d", i, newPos);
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
        if (!buttonOffTimeSet[row][column]) {
          if (!buttonStates[row][column]) {
            buttonStateChanged(row, column, true);
          }
        }
      } else {
        if (!buttonOffTimeSet[row][column]) {
          if (buttonStates[row][column]) {
            buttonOffStartTime[row][column] = now;
            buttonOffTimeSet[row][column] = true;
          }
        }
      }

      if (buttonOffTimeSet[row][column] &&
          now - buttonOffStartTime[row][column] > buttonDebounceMillis) {
        buttonOffTimeSet[row][column] = false;
        buttonOffStartTime[row][column] = 0;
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
  logger.debug("%lu - button at row %d col %d changed to: %s", millis(), row, column, newState ? "ON" : "OFF");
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
    break;
  case WifiModule::ConnectionResult::NOT_CONNECTED:
    digitalWrite(redLedPin, 1);
    break;
  }
}

void mqttConnectionCallback(MqttModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
  case MqttModule::ConnectionResult::CONNECTED:
    digitalWrite(yellowLedPin, 0);
    break;
  case MqttModule::ConnectionResult::NOT_CONNECTED:
    digitalWrite(yellowLedPin, 1);
    break;
  }
}

void mqttMessageSendCallback(bool success) {
  if (success) {
    greenLedTurnOn();
  } else {
    digitalWrite(yellowLedPin, 1);
    greenLedTurnOff();
  }
}

void setupMqttTopics() {
  // optional place to add additional topics

  // general module
  generalMqttSubscriber.setup(mqttModule.getBaseMqttTopic());
  const char** generalTopics;
  size_t generalTopicCount;
  generalMqttSubscriber.getTopics(&generalTopics, &generalTopicCount);
  mqttModule.addTopics(generalTopics, generalTopicCount);
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  // optional place to handle additional topics

  // general module
  generalMqttSubscriber.mqttCallback(topic, payload, length);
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
