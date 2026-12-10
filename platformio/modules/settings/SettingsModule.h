#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_http_server.h>
#include <esp_timer.h>

#include "FactoryResetModule.h"
#include "Messages.h"
#include "http/HttpAuthenticator.h"
#include "http/InfoSection.h"
#include "http/SettingsSection.h"
#include "log/LogBuffer.h"
#include "log/LogLevelSetting.h"
#include "log/Logger.h"

#ifndef MQTT_MAX_CERT_SIZE
#define MQTT_MAX_CERT_SIZE 4096
#endif

#ifndef DEBUG_HTTP_SERVER
#define DEBUG_HTTP_SERVER 0
#endif

class SettingsModule {
public:
  SettingsModule(
      FactoryResetModule& factoryResetModule,
      Logger& logger,
      LogBuffer& logBuffer,
      LogLevelSetting& logLevelSetting,
      SettingsSection** sections = nullptr,
      size_t sectionCount = 0,
      InfoSection** infoSections = nullptr,
      size_t infoSectionCount = 0,
      HttpAuthenticator* authenticator = nullptr);

  void setup();

  bool isServerRunning() const {
    return _server != nullptr;
  }

private:
  static constexpr size_t POST_BUF_SIZE = MQTT_MAX_CERT_SIZE + 2560;
  static constexpr uint64_t RESTART_DELAY_US = 300000ULL;
  // On the httpd task stack (8 KB); one chunk of /log/data
  static constexpr size_t LOG_CHUNK_SIZE = 1024;
  static_assert(LOG_CHUNK_SIZE >= LogBuffer::MIN_READ_SIZE, "the longest log line must fit");

  httpd_handle_t _server = nullptr;
  esp_timer_handle_t _restartTimer = nullptr;
  uint32_t _bootId = 0;
  Preferences _preferences;
  FactoryResetModule& _factoryResetModule;
  SettingsSection** _sections = nullptr;
  size_t _sectionCount = 0;
  InfoSection** _infoSections = nullptr;
  size_t _infoSectionCount = 0;
  HttpAuthenticator* _authenticator = nullptr;
  Logger& _logger;
  LogBuffer& _logBuffer;
  LogLevelSetting& _logLevelSetting;
  char _postBuf[POST_BUF_SIZE]; // (stored in BSS, if object is global)

  void registerUri(const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*));
  esp_err_t handleRequest(httpd_req_t* req, const char* label, esp_err_t (SettingsModule::*handler)(httpd_req_t*));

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
  esp_err_t handleLog(httpd_req_t* req);
  esp_err_t handleLogData(httpd_req_t* req);
  esp_err_t handleLogLevel(httpd_req_t* req);
  esp_err_t handleFavicon(httpd_req_t* req);
  esp_err_t handleNotFound(httpd_req_t* req);

  Language getLanguage();
  void sendDeviceName(httpd_req_t* req);
  void sendRebootPollScript(httpd_req_t* req, const char* targetUrl, bool autoStart);
  esp_err_t sendRestartWaitPage(httpd_req_t* req, const char* title, const char* text, const char* targetUrl);
  void scheduleRestart();

#ifdef DOCUMENTATION_URL
  void getDocumentationUrl(char* outBuf, size_t bufSize, Language lang);
#endif
};
