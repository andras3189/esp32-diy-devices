#pragma once

#include <Preferences.h>

#include "http/SettingsSection.h"

#ifndef MQTT_MAX_CERT_SIZE
#define MQTT_MAX_CERT_SIZE 4096
#endif

class MqttSettingsSection : public SettingsSection {
public:
  void renderHtml(httpd_req_t* req, Language lang) override;
  void save(const HttpFormParser& form) override;

private:
  Preferences _preferences;
  char _mqttCaCert[MQTT_MAX_CERT_SIZE]; // (stored in BSS, if object is global)
};
