#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Update.h>

#include "FactoryResetModule.h"
#include "Messages.h"

#ifndef MQTT_MAX_CERT_SIZE
#define MQTT_MAX_CERT_SIZE 4096
#endif

#ifndef AUDIO_SETTINGS_ENABLED
#define AUDIO_SETTINGS_ENABLED 0
#endif

class SettingsModule {
public:
  SettingsModule(FactoryResetModule& factoryResetModule);

  void setup();
  void loop();

private:
  WebServer _server;
  Preferences _preferences;
  FactoryResetModule& _factoryResetModule;
  char _mqttCaCert[MQTT_MAX_CERT_SIZE]; // (stored in BSS, if object is global)

  Language getLanguage();
  void sendValue(const char* value);
  void sendDeviceName();

  void handleMenu();
  void handleInfo();
  void handleRoot();
  void handleSave();
  void handleSaved();
  void handleFactoryResetConfirm();
  void handleFactoryReset();
  void handleRestart();
  void handleRestarted();
  void handleUpdateForm();
  void handleUpdateResponse();
  void handleUpdateUpload();
  void handleFavicon();
  void handleNotFound();

  int _dbgClientFd = -1;
  uint16_t _dbgClientPort = 0;
  unsigned long _dbgAcceptMs = 0;
  unsigned long _dbgHandlerEndMs = 0;
  bool _dbgHandlerRan = false;

  void logClientAccepted(unsigned long now);
  void logClientClosed(unsigned long now);
  void runLogged(const char* label, void (SettingsModule::*handler)());

#ifdef DOCUMENTATION_URL
  void getDocumentationUrl(char* outBuf, size_t bufSize, Language lang);
#endif
};
