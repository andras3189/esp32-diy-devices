
#ifndef GREEN_LED_PIN
#define GREEN_LED_PIN 0
#endif

#ifndef CLOCK_MODULE_ENABLED
#define CLOCK_MODULE_ENABLED 0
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

#define MINIMP3_ONLY_MP3
#define MINIMP3_IMPLEMENTATION // csak egyszer, egy .cpp fájlban!

#include <Arduino.h>
#include <ArduinoJson.h>
#include <OneButton.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <LittleFS.h>

#include <esp_system.h>

#include "fileSystem/EspFileSystem.h"
#include "gpio/EspAdcReader.h"
#include "log/EspLogBuffer.h"
#include "log/EspLogger.h"
#include "preferences/EspPreferencesStorage.h"
#include "ota/OtaAppValidator.h"
#include "time/EspTimeProvider.h"
#include "watchdog/TaskWatchdog.h"

#if NEOPIXEL == 1
#include "MqttRgbLedEventListener.h"
#include "RgbLedModule.h"
#include "RgbLedMqttSubscriber.h"
#include "RgbLedStatusCollector.h"
#include <Adafruit_NeoPixel.h>
#endif

#if CLOCK_MODULE_ENABLED == 1
#include "ClockModule.h"
#include "ClockMqttSubscriber.h"
#include "ClockStatusCollector.h"
#include "MqttClockEventListener.h"
#endif

#include "MqttModule.h"

#if PHOTORESISTOR_ENABLED == 1
#include "MqttPhotoresistorEventListener.h"
#include "PhotoresistorConfig.h"
#include "PhotoresistorModule.h"
#include "PhotoresistorStatusCollector.h"
#endif

#if SHT40_ENABLED == 1
#include "Sht40Config.h"
#include "Sht40Module.h"
#include "Sht40StatusCollector.h"
#include "Sht40TelemetryCollector.h"
#endif

#include "Esp32HighPrecisionTimeModule.h"
#include "Esp32SystemTimeModule.h"
#include "HighPrecisionTimeTelemetryCollector.h"
#include "SystemTimeStatusCollector.h"
#include "WifiModule.h"
#include "WifiTelemetryCollector.h"
#include "MqttTelemetryCollector.h"
#include "FactoryResetModule.h"
#include "AudioSettingsSection.h"
#include "AuthSettingsSection.h"
#include "http/BasicAuthenticator.h"
#include "MqttSettingsSection.h"
#include "HighPrecisionTimeInfoSection.h"
#include "HighPrecisionTimeSettingsSection.h"
#include "NtpInfoSection.h"
#include "NtpSettingsSection.h"
#include "SettingsModule.h"
#include "SystemInfoSection.h"
#include "WifiInfoSection.h"
#include "WifiSettingsSection.h"

#include "sdkconfig.h"

#include "AudioMqttSubscriber.h"
#include "AudioStatusCollector.h"
#include "AudioTelemetryCollector.h"
#include "Esp32StandardAudioModule.h"
#include "MqttAudioEventListener.h"
#include "output/I2SAudioOutput.h"
#include "StandardAudioConfig.h"
#include "decoder/Mp3Decoder.h"
#include "decoder/WavDecoder.h"
#include "sampleProcessor/StandardAudioSampleProcessor.h"

#include "Esp32FileStorageModule.h"
#include "FileStorageMqttSubscriber.h"
#include "FileStorageStatusCollector.h"
#include "MqttFileStorageEventListener.h"

#include "GeneralStatusCollector.h"
#include "GeneralTelemetryCollector.h"
#include "GeneralModule.h"
#include "GeneralMqttSubscriber.h"
#include "MqttGeneralEventListener.h"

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

// loop intervals
const unsigned long wifiLoopInterval = 5000;
const unsigned long mqttLoopInterval = 2500;
const unsigned long clockLoopInterval = 500;
const unsigned long sht40LoopInterval = 5000;
const unsigned long photoresistorLoopInterval = 200;
const unsigned long volumeChangeDurationMs = 500;

// Task watchdog: longer than the slowest single blocking call of a watched task
// (HTTP connect + response header read in HTTPClient: 5 s + 5 s, plus DNS)
const uint32_t taskWatchdogTimeoutMs = 30000;

// esp32-hal
EspAdcReader adcReader;
EspTimeProvider timeProvider;
EspLogBuffer logBuffer;
EspLogger logger(logBuffer);
EspPreferencesStorage preferencesStorage;
EspFileSystem fileSystem;
OtaAppValidator otaAppValidator(logger);

// OTA rollback: keep a freshly OTA-installed firmware in "pending verify" state until otaAppValidator confirms it.
// Without this override Arduino marks every new firmware valid right at boot.
extern "C" bool verifyRollbackLater() {
  return true;
}

// wifi module
WifiModule wifiModule(wifiLoopInterval, logger);
WifiTelemetryCollector wifiTelemetryCollector(wifiModule);

// system time module
Esp32SystemTimeModule systemTimeModule(preferencesStorage, timeProvider, logger);
SystemTimeStatusCollector systemTimeStatusCollector(systemTimeModule);

// high precision time sync (synchronized audio start)
Esp32HighPrecisionTimeModule highPrecisionTimeModule(preferencesStorage, timeProvider, logger);
HighPrecisionTimeTelemetryCollector highPrecisionTimeTelemetryCollector(highPrecisionTimeModule);

// mqtt module
WiFiClient espClient;          // mqtt - no ssl
WiFiClientSecure espClientSsl; // mqtt + ssl
MqttModule mqttModule(mqttLoopInterval, logger);
MqttTelemetryCollector mqttTelemetryCollector(mqttModule);

// clock module
#if CLOCK_MODULE_ENABLED == 1
ClockConfig clockConfig{
    .clkPin = clockClkPin,
    .dioPin = clockDioPin,
    .loopInterval = clockLoopInterval};
ClockModule clockModule(clockConfig, logger);
ClockMqttSubscriber clockMqttSubscriber(mqttModule, clockModule, logger);
ClockStatusCollector clockStatusCollector(clockModule);
MqttClockEventListener mqttClockEventListener(mqttModule, clockStatusCollector);
#endif

// sht40 module
#if SHT40_ENABLED == 1
Sht40Config sht40Config{
    .sdaPin = sht40SdaPin,
    .sclPin = sht40SclPin,
    .loopInterval = sht40LoopInterval,
    .printToSerial = false};
Sht40Module sht40Module(sht40Config, logger);
Sht40StatusCollector sht40StatusCollector(sht40Module);
Sht40TelemetryCollector sht40TelemetryCollector(sht40Module);
#endif

// photoresistor module
#if PHOTORESISTOR_ENABLED == 1
PhotoresistorConfig photoresistorConfig{
    .inputPin = photoresistorPin,
    .loopInterval = photoresistorLoopInterval,
    .minDebounceMs = 600,
    .maxDebounceMs = 2000,
    .changeThreshold = 300,
    .eventListenerCallDebounceMs = 1000,
    .printToSerial = false};
PhotoresistorModule photoresistorModule(photoresistorConfig, adcReader, timeProvider, logger);
PhotoresistorStatusCollector photoresistorStatusCollector(photoresistorModule);
MqttPhotoresistorEventListener mqttPhotoresistorEventListener(mqttModule, photoresistorStatusCollector);
#endif

// audio module
WavDecoder wavDecoder;
Mp3Decoder mp3Decoder;
I2SAudioOutput audioOutput(
    I2SAudioOutputConfig{
        .doutPin = AUDIO_DOUT_PIN,
        .bclkPin = AUDIO_BCLK_PIN,
        .lrcPin = AUDIO_LRC_PIN,
        .sdPin = AUDIO_SD_PIN},
    logger);
StandardAudioConfig audioConfig{.volumeChangeDurationMs = volumeChangeDurationMs};
StandardAudioSampleProcessor audioSampleProcessor;
Esp32StandardAudioModule audioModule(
    audioConfig, audioOutput, audioSampleProcessor, preferencesStorage, timeProvider, logger);
AudioMqttSubscriber commonAudioMqttSubscriber(mqttModule, audioModule, logger);
AudioMqttSubscriber audioMqttSubscriber(mqttModule, audioModule, logger);
AudioStatusCollector audioStatusCollector(audioModule);
AudioTelemetryCollector audioTelemetryCollector(audioModule);
MqttAudioEventListener audioEventListener(mqttModule, audioStatusCollector, timeProvider);

// file storage module
Esp32FileStorageModule fileStorageModule(fileSystem, timeProvider, logger);
FileStorageMqttSubscriber commonFileStorageMqttSubscriber(mqttModule, fileStorageModule, logger);
FileStorageMqttSubscriber fileStorageMqttSubscriber(mqttModule, fileStorageModule, logger);
FileStorageStatusCollector fileStorageStatusCollector(fileStorageModule, fileSystem);
MqttFileStorageEventListener fileStorageEventListener(mqttModule, fileStorageStatusCollector);

#if NEOPIXEL == 1
RgbLedModule onBoardRgbLedModule(1, 48, "rgbLed");
RgbLedMqttSubscriber onBoardRgbLedMqttSubsriber(mqttModule, onBoardRgbLedModule, logger);
RgbLedStatusCollector onBoardRgbLedStatusCollector(onBoardRgbLedModule);
MqttRgbLedEventListener onBoardRgbLedEventListener(mqttModule, onBoardRgbLedStatusCollector);
#endif

// factory reset module
FactoryResetModule factoryResetModule(greenLedPin, 10000, logger);

// settings module
WifiSettingsSection wifiSettingsSection;
MqttSettingsSection mqttSettingsSection;
NtpSettingsSection ntpSettingsSection;
HighPrecisionTimeSettingsSection highPrecisionTimeSettingsSection;
AudioSettingsSection audioSettingsSection;
AuthSettingsSection authSettingsSection;
SettingsSection* settingsSections[] = {
    &wifiSettingsSection,
    &mqttSettingsSection,
    &ntpSettingsSection,
    &highPrecisionTimeSettingsSection,
    &audioSettingsSection,
    &authSettingsSection,
};
SystemInfoSection systemInfoSection;
WifiInfoSection wifiInfoSection;
NtpInfoSection ntpInfoSection(systemTimeModule);
HighPrecisionTimeInfoSection highPrecisionTimeInfoSection(highPrecisionTimeModule);
InfoSection* infoSections[] = {
    &systemInfoSection,
    &wifiInfoSection,
    &ntpInfoSection,
    &highPrecisionTimeInfoSection,
};
BasicAuthenticator basicAuthenticator;
SettingsModule settingsModule(
    factoryResetModule,
    logger,
    settingsSections, std::size(settingsSections),
    infoSections, std::size(infoSections),
    &basicAuthenticator);

GeneralConfig generalConfig{
    .telemetrySendFrequency = 120000 // ms
};
GeneralModule generalModule(generalConfig, logger);
GeneralStatusCollector generalStatusCollector;
GeneralTelemetryCollector generalTelemetryCollector(generalModule);

// collector lists
StatusCollector* statusCollectors[] = {
#if CLOCK_MODULE_ENABLED == 1
    &clockStatusCollector,
#endif
#if SHT40_ENABLED == 1
    &sht40StatusCollector,
#endif
    &systemTimeStatusCollector,
#if PHOTORESISTOR_ENABLED == 1
    &photoresistorStatusCollector,
#endif
    &audioStatusCollector,
#if NEOPIXEL == 1
    &onBoardRgbLedStatusCollector,
#endif
    &generalStatusCollector,
};

TelemetryCollector* telemetryCollectors[] = {
    &generalTelemetryCollector,
    &mqttTelemetryCollector,
    &wifiTelemetryCollector,
    &highPrecisionTimeTelemetryCollector,
    &audioTelemetryCollector,
#if SHT40_ENABLED == 1
    &sht40TelemetryCollector,
#endif
};

// general module
MqttGeneralEventListener mqttGeneralEventListener(
    mqttModule,
    statusCollectors, std::size(statusCollectors),
    telemetryCollectors, std::size(telemetryCollectors));
GeneralMqttSubscriber generalMqttSubscriber(mqttModule, generalModule);

// function definitions
void printDeviceData();
void aquireMacAddress();
void setupMqttTopics();
void mqttCallback(char*, byte*, unsigned int);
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
void checkMenuconfigSettings();

void setupLogBuffer();

void setup() {
  Serial.begin(115200);
  delay(100);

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

  bool button0PressedAtStartUp = buttonCount > 0 && digitalRead(buttonPins[0]) == LOW;

  if (button0PressedAtStartUp) {
    factoryResetModule.checkAndPerformFactoryReset(buttonPins[0]);
  }

  setupLogBuffer();
  printDeviceData();
  // aquireMacAddress();
  checkMenuconfigSettings();
  otaAppValidator.setup();

  esp_err_t wdtErr = configureTaskWatchdog(taskWatchdogTimeoutMs);
  if (wdtErr != ESP_OK) {
    Serial.printf("Task watchdog reconfigure failed: %s\n", esp_err_to_name(wdtErr));
  }

#if NEOPIXEL == 1
  // neopixel
  onBoardRgbLedModule.setup();
  onBoardRgbLedModule.setOfflineColor(0, 0, 0, 0);
#endif

  // display
#if CLOCK_MODULE_ENABLED == 1
  clockModule.setup();
#endif

  wifiModule.setConnectionCallback(wifiConnectionCallback);

  // wifi
  wifiModule.setup(button0PressedAtStartUp);

  // settings server
  settingsModule.setup();

  // system time
  systemTimeModule.setup(wifiModule.isAPMode());
  highPrecisionTimeModule.setup(wifiModule.isAPMode());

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

#if CLOCK_MODULE_ENABLED == 1
  // display
  clockModule.setEventListener(&mqttClockEventListener);
#endif

#if PHOTORESISTOR_ENABLED == 1
  // photoresistor
  photoresistorModule.setEventListener(&mqttPhotoresistorEventListener);
#endif

#if SHT40_ENABLED == 1
  // sht40
  sht40Module.setup();
#endif

#if NEOPIXEL == 1
  // neopixel
  onBoardRgbLedModule.setEventListener(&onBoardRgbLedEventListener);
#endif

  // audio
  audioModule.addDecoder(wavDecoder);
  audioModule.addDecoder(mp3Decoder);
  audioModule.setSyncClock(&highPrecisionTimeModule);
  audioModule.setup();
  audioModule.setEventListener(&audioEventListener);

  // file storage
  fileStorageModule.setup();
  fileStorageModule.setEventListener(&fileStorageEventListener);

  // buttons
  for (int i = 0; i < buttonCount; i++) {
    buttons[i].setup(buttonPins[i], INPUT_PULLUP, true);
    // buttons[i].setClickMs(200);
  }
  attachButtonHandlers();

  delay(200);
}

// Allocates the log buffer shown on the settings web page; messages logged before it are only on Serial
void setupLogBuffer() {
  if (!logBuffer.begin()) {
    logger.error("Log buffer allocation failed (%u bytes, %s), the web log is empty\n",
                 static_cast<unsigned>(EspLogBuffer::STORAGE_SIZE), EspLogBuffer::STORAGE_NAME);
    return;
  }
  logger.info("Log buffer: %u bytes in %s, %u lines\n", static_cast<unsigned>(EspLogBuffer::STORAGE_SIZE),
              EspLogBuffer::STORAGE_NAME, static_cast<unsigned>(EspLogBuffer::STORAGE_SIZE / LogBuffer::SLOT_SIZE));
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

#if CLOCK_MODULE_ENABLED == 1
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

  // file storage
  fileStorageEventListener.loop();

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
}

void wifiConnectionCallback(WifiModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
  case WifiModule::ConnectionResult::CONNECTED:
    Serial.println("WiFi connected");
    break;
  case WifiModule::ConnectionResult::NOT_CONNECTED:
    Serial.println("WiFi disconnected");
    break;
  }
  updateErrorDisplay();
}

void mqttConnectionCallback(MqttModule::ConnectionResult connectionResult) {
  switch (connectionResult) {
  case MqttModule::ConnectionResult::CONNECTED:
    Serial.println("MQTT connected");
    break;
  case MqttModule::ConnectionResult::NOT_CONNECTED:
    Serial.println("MQTT disconnected");
    break;
  }
  updateErrorDisplay();
}

void mqttMessageSendCallback(bool success) {
  if (success) {
    greenLedTurnOn();
  } else {
    // digitalWrite(yellowLedPin, 1);
    greenLedTurnOff();
    Serial.println("MQTT publish failed");
  }
}

void setupMqttTopics() {
#if CLOCK_MODULE_ENABLED == 1
  // clock topics
  clockMqttSubscriber.setup(mqttModule.getBaseMqttTopic());
  const char** clockTopics;
  size_t clockTopicCount;
  clockMqttSubscriber.getTopics(&clockTopics, &clockTopicCount);
  mqttModule.addTopics(clockTopics, clockTopicCount);
#endif

  // common audio topics
  commonAudioMqttSubscriber.setup(mqttModule.getCommonBaseMqttTopic());
  const char** commonAudioTopics;
  size_t commonAudioTopicCount;
  commonAudioMqttSubscriber.getTopics(&commonAudioTopics, &commonAudioTopicCount);
  mqttModule.addTopics(commonAudioTopics, commonAudioTopicCount);

  // audio topics
  audioMqttSubscriber.setup(mqttModule.getBaseMqttTopic());
  const char** audioTopics;
  size_t audioTopicCount;
  audioMqttSubscriber.getTopics(&audioTopics, &audioTopicCount);
  mqttModule.addTopics(audioTopics, audioTopicCount);

  // common file storage topics
  commonFileStorageMqttSubscriber.setup(mqttModule.getCommonBaseMqttTopic());
  const char** commonFileStorageTopics;
  size_t commonFileStorageTopicCount;
  commonFileStorageMqttSubscriber.getTopics(&commonFileStorageTopics, &commonFileStorageTopicCount);
  mqttModule.addTopics(commonFileStorageTopics, commonFileStorageTopicCount);

  // file storage topics
  fileStorageMqttSubscriber.setup(mqttModule.getBaseMqttTopic());
  const char** fileStorageTopics;
  size_t fileStorageTopicCount;
  fileStorageMqttSubscriber.getTopics(&fileStorageTopics, &fileStorageTopicCount);
  mqttModule.addTopics(fileStorageTopics, fileStorageTopicCount);

#if NEOPIXEL == 1
  onBoardRgbLedMqttSubsriber.setup(mqttModule.getBaseMqttTopic());
  const char** onBoardRgbLedTopics;
  size_t onBoardRgbLedTopicCount;
  onBoardRgbLedMqttSubsriber.getTopics(&onBoardRgbLedTopics, &onBoardRgbLedTopicCount);
  mqttModule.addTopics(onBoardRgbLedTopics, onBoardRgbLedTopicCount);
#endif

  // general topics
  generalMqttSubscriber.setup(mqttModule.getBaseMqttTopic());
  const char** generalTopics;
  size_t generalTopicCount;
  generalMqttSubscriber.getTopics(&generalTopics, &generalTopicCount);
  mqttModule.addTopics(generalTopics, generalTopicCount);
}

void mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
#if CLOCK_MODULE_ENABLED == 1
  clockMqttSubscriber.mqttCallback(topic, payload, length);
#endif
#if NEOPIXEL == 1
  onBoardRgbLedMqttSubsriber.mqttCallback(topic, payload, length);
#endif
  commonAudioMqttSubscriber.mqttCallback(topic, payload, length);
  audioMqttSubscriber.mqttCallback(topic, payload, length);
  commonFileStorageMqttSubscriber.mqttCallback(topic, payload, length);
  fileStorageMqttSubscriber.mqttCallback(topic, payload, length);
  generalMqttSubscriber.mqttCallback(topic, payload, length);
}

void updateErrorDisplay() {
  if (!wifiModule.isConnected()) {
#if NEOPIXEL == 1
    onBoardRgbLedModule.setOfflineColor(0, 255, 0, 0);
#endif
  } else if (mqttModule.isActive() && !mqttModule.isConnected()) {
#if NEOPIXEL == 1
    onBoardRgbLedModule.setOfflineColor(0, 255, 255, 0);
#endif
  } else {
#if NEOPIXEL == 1
    onBoardRgbLedModule.setOfflineColor(0, 0, 0, 0);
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

#if BUTTON_COUNT > 2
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

#if BUTTON_COUNT > 3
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

#if BUTTON_COUNT > 4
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
}

static void handleDoubleClick(int index) {
  Serial.printf("Double clicked %d\n", index);
  char topic[50];
  snprintf(topic, sizeof(topic), "status/button_%d", index);
  mqttModule.sendMqttMessage(topic, "doubleClick");
}

static void handleLongPressStart(int index) {
  Serial.printf("Long press start %d\n", index);
  char topic[50];
  snprintf(topic, sizeof(topic), "status/button_%d", index);
  mqttModule.sendMqttMessage(topic, "longPressStart");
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

  Serial.println("=== LittleFS ===");
  if (LittleFS.begin()) {
    Serial.printf("Total: %u\n", LittleFS.totalBytes());
    Serial.printf("Used: %u\n", LittleFS.usedBytes());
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
