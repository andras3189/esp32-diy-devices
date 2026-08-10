#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <Preferences.h>

class SettingsModule {
public:
  SettingsModule();

  void setup();
  void loop();

private:
  WebServer _server;
  Preferences _preferences;

  void handleRoot();
  void handleSave();
  void handleNotFound();
};
