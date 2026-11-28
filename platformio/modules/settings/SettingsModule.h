#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_http_server.h>
#include <esp_timer.h>

#include "FactoryResetModule.h"
#include "Messages.h"

#ifndef MQTT_MAX_CERT_SIZE
#define MQTT_MAX_CERT_SIZE 4096
#endif

#ifndef AUDIO_SETTINGS_ENABLED
#define AUDIO_SETTINGS_ENABLED 0
#endif

#ifndef DEBUG_HTTP_SERVER
#define DEBUG_HTTP_SERVER 0
#endif

class SettingsModule {
public:
  SettingsModule(FactoryResetModule& factoryResetModule);

  void setup();
  void loop();

private:
  static constexpr size_t POST_BUF_SIZE = MQTT_MAX_CERT_SIZE + 2560;
  static constexpr size_t MAX_FORM_FIELDS = 32;
  static constexpr uint64_t RESTART_DELAY_US = 300000ULL;

  struct FormField {
    const char* key;
    const char* value;
  };

  httpd_handle_t _server = nullptr;
  esp_timer_handle_t _restartTimer = nullptr;
  uint32_t _bootId = 0;
  Preferences _preferences;
  FactoryResetModule& _factoryResetModule;
  char _mqttCaCert[MQTT_MAX_CERT_SIZE]; // (stored in BSS, if object is global)
  char _postBuf[POST_BUF_SIZE];         // (stored in BSS, if object is global)

  void registerUri(const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*));
  esp_err_t runLogged(httpd_req_t* req, const char* label, esp_err_t (SettingsModule::*handler)(httpd_req_t*));
  void scheduleRestart();

  Language getLanguage();
  void beginHtmlResponse(httpd_req_t* req);
  void sendChunk(httpd_req_t* req, const char* str);
  void endHtmlResponse(httpd_req_t* req);
  void sendValue(httpd_req_t* req, const char* value);
  void sendDeviceName(httpd_req_t* req);
  void sendRebootPollScript(httpd_req_t* req, const char* targetUrl, bool autoStart);
  esp_err_t sendRestartWaitPage(httpd_req_t* req, const char* title, const char* text, const char* targetUrl);

  bool readPostBody(httpd_req_t* req, char* buf, size_t bufSize);
  static size_t parseUrlEncodedForm(char* body, FormField* fields, size_t maxFields);
  static bool hasFormArg(const FormField* fields, size_t count, const char* key);
  static const char* getFormArg(const FormField* fields, size_t count, const char* key);

  esp_err_t handleMenu(httpd_req_t* req);
  esp_err_t handleInfo(httpd_req_t* req);
  esp_err_t handleRoot(httpd_req_t* req);
  esp_err_t handleSave(httpd_req_t* req);
  esp_err_t handleSaved(httpd_req_t* req);
  esp_err_t handleFactoryResetConfirm(httpd_req_t* req);
  esp_err_t handleFactoryReset(httpd_req_t* req);
  esp_err_t handleRestart(httpd_req_t* req);
  esp_err_t handleRestarted(httpd_req_t* req);
  esp_err_t handleUpdateForm(httpd_req_t* req);
  esp_err_t handleUpdateUpload(httpd_req_t* req);
  esp_err_t handlePing(httpd_req_t* req);
  esp_err_t handleFavicon(httpd_req_t* req);
  esp_err_t handleNotFound(httpd_req_t* req);

#ifdef DOCUMENTATION_URL
  void getDocumentationUrl(char* outBuf, size_t bufSize, Language lang);
#endif
};
