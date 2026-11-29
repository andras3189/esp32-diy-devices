#include "SettingsModule.h"
#include <WiFi.h>
#include <esp_random.h>
#include <esp_system.h>
#include <mbedtls/base64.h>

#include "AuthSettingsSection.h"
#include "http/HtmlChunkWriter.h"
#include "http/HttpFormParser.h"
#include "preferences/PreferencesUpdater.h"

static const char* PAGE_HEAD = R"rawhtml(<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Device Settings</title>
  <style>
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
      background-color: #121212; color: #e0e0e0; margin: 0; padding: 20px;
    }
    .card {
      background-color: #1e1e1e; max-width: 450px; margin: 0 auto; padding: 24px;
      border-radius: 12px; box-shadow: 0 4px 16px rgba(0,0,0,0.5);
    }
    .device-name {
      text-align: center; color: #90caf9; font-size: 14px; font-weight: 500;
      margin-top: -6px; margin-bottom: 18px; word-break: break-all;
    }
    h2 { color: #4caf50; margin-top: 0; text-align: center; }
    h3 { color: #90caf9; border-bottom: 1px solid #333; padding-bottom: 6px; margin-top: 20px; }
    label { display: block; margin: 10px 0 4px 0; font-size: 14px; color: #b0bec5; }
    input[type=text], input[type=password], input[type=number], select {
      width: 100%; padding: 10px; border-radius: 6px; border: 1px solid #333;
      background-color: #2c2c2c; color: #fff; box-sizing: border-box; font-size: 14px;
    }
    input:focus, select:focus { outline: none; border-color: #4caf50; }
    button, a.btn, a.btn-secondary, a.btn-danger {
      display: block; width: 100%; padding: 12px; margin-top: 16px; border: none;
      border-radius: 6px; font-size: 16px; font-weight: bold; cursor: pointer;
      text-align: center; text-decoration: none; box-sizing: border-box; color: #fff;
    }
    button, a.btn { background-color: #4caf50; }
    button:hover, a.btn:hover { background-color: #45a049; }
    button.btn-secondary, a.btn-secondary { background-color: #555; }
    button.btn-secondary:hover, a.btn-secondary:hover { background-color: #666; }
    button.btn-danger, a.btn-danger { background-color: #c0392b; }
    button.btn-danger:hover, a.btn-danger:hover { background-color: #a93226; }
    .info-row {
      display: flex; justify-content: space-between; padding: 6px 0;
      border-bottom: 1px solid #2a2a2a; font-size: 14px; align-items: center;
    }
    .info-label { color: #b0bec5; font-weight: normal; }
    .info-val { color: #fff; font-weight: 500; text-align: right; word-break: break-all; }
  </style>
</head>
<body>
  <div class="card">
)rawhtml";

static const char* PAGE_FOOTER = R"rawhtml(
  </div>
</body>
</html>
)rawhtml";

SettingsModule::SettingsModule(
  FactoryResetModule& factoryResetModule,
  SettingsSection** sections,
  size_t sectionCount,
  InfoSection** infoSections,
  size_t infoSectionCount)
  : _factoryResetModule(factoryResetModule),
    _sections(sections),
    _sectionCount(sectionCount),
    _infoSections(infoSections),
    _infoSectionCount(infoSectionCount) {}

Language SettingsModule::getLanguage() {
  _preferences.begin("sys", true);
  uint8_t lang = _preferences.getUChar("lang", static_cast<uint8_t>(DEFAULT_LANGUAGE));
  _preferences.end();
  return static_cast<Language>(lang);
}

void SettingsModule::beginHtmlResponse(httpd_req_t* req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Connection", "close");
}

void SettingsModule::endHtmlResponse(httpd_req_t* req) {
  httpd_resp_send_chunk(req, nullptr, 0);
}

void SettingsModule::scheduleRestart() {
  if (_restartTimer == nullptr) {
    esp_timer_create_args_t timerArgs = {};
    timerArgs.callback = [](void*) { ESP.restart(); };
    timerArgs.name = "settings_restart";
    esp_timer_create(&timerArgs, &_restartTimer);
  }
  if (_restartTimer != nullptr) {
    esp_timer_stop(_restartTimer);
    esp_timer_start_once(_restartTimer, RESTART_DELAY_US);
  }
}

void SettingsModule::sendRebootPollScript(httpd_req_t* req, const char* targetUrl, bool autoStart) {
  char bootIdHex[16];
  snprintf(bootIdHex, sizeof(bootIdHex), "%08lx", static_cast<unsigned long>(_bootId));

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <script>
      var prevBoot = ')rawhtml");
  HtmlChunkWriter::sendChunk(req, bootIdHex);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(';
      function waitReboot() {
        var xhr = new XMLHttpRequest();
        xhr.open('GET', '/ping?t=' + Date.now(), true);
        xhr.timeout = 1000;
        xhr.onload = function() {
          if (xhr.status === 200 && xhr.responseText && xhr.responseText !== prevBoot) {
            window.location.replace(')rawhtml");
  HtmlChunkWriter::sendChunk(req, targetUrl);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(');
            return;
          }
          setTimeout(waitReboot, 1000);
        };
        xhr.onerror = function() { setTimeout(waitReboot, 1000); };
        xhr.ontimeout = function() { setTimeout(waitReboot, 1000); };
        xhr.send();
      })rawhtml");
  if (autoStart) {
    HtmlChunkWriter::sendChunk(req, "\n      setTimeout(waitReboot, 1500);");
  }
  HtmlChunkWriter::sendChunk(req, "\n    </script>\n");
}

esp_err_t SettingsModule::sendRestartWaitPage(
  httpd_req_t* req, const char* title, const char* text, const char* targetUrl) {
  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <div style="text-align:center;">
      <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, title);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, text);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    </div>)rawhtml");
  sendRebootPollScript(req, targetUrl, true);
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

void SettingsModule::sendDeviceName(httpd_req_t* req) {
  char deviceName[65] = "";
  _preferences.begin("sys", true);
  size_t read = _preferences.getBytes("name", deviceName, sizeof(deviceName) - 1);
  _preferences.end();

  if (read > 0) {
    deviceName[read] = '\0';
  } else {
    deviceName[0] = '\0';
  }

  if (deviceName[0] == '\0') {
    const char* hostname = WiFi.getHostname();
    if (hostname != nullptr) {
      strncpy(deviceName, hostname, sizeof(deviceName) - 1);
      deviceName[sizeof(deviceName) - 1] = '\0';
    }
  }

  HtmlChunkWriter::sendChunk(req, R"rawhtml(<div class="device-name">)rawhtml");
  if (deviceName[0] != '\0') {
    HtmlChunkWriter::sendEscaped(req, deviceName);
#ifdef DEVICE_MODEL
    HtmlChunkWriter::sendChunk(req, " | ");
    HtmlChunkWriter::sendEscaped(req, DEVICE_MODEL);
#endif
  } else {
#ifdef DEVICE_MODEL
    HtmlChunkWriter::sendEscaped(req, DEVICE_MODEL);
#endif
  }
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</div>)rawhtml");
}

void SettingsModule::registerUri(const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*)) {
  httpd_uri_t route = {};
  route.uri = uri;
  route.method = method;
  route.handler = handler;
  route.user_ctx = this;
  httpd_register_uri_handler(_server, &route);
}

esp_err_t SettingsModule::runLogged(
  httpd_req_t* req, const char* label, esp_err_t (SettingsModule::*handler)(httpd_req_t*)) {
#if DEBUG_HTTP_SERVER == 1
  unsigned long startMs = millis();
  int fd = httpd_req_to_sockfd(req);
  Serial.printf("[HTTP %lums] START  %s (fd=%d)\n", startMs, label, fd);

  if (!checkAuth(req)) {
    unsigned long endMs = millis();
    Serial.printf("[HTTP %lums] AUTH_FAIL %s (fd=%d, took=%lums)\n", endMs, label, fd, endMs - startMs);
    return ESP_OK;
  }

  esp_err_t res = (this->*handler)(req);

  unsigned long endMs = millis();
  Serial.printf("[HTTP %lums] END    %s (fd=%d, handler_took=%lums)\n", endMs, label, fd, endMs - startMs);
  return res;
#else
  (void)label;
  if (!checkAuth(req)) {
    return ESP_OK;
  }
  return (this->*handler)(req);
#endif
}

void SettingsModule::setup() {
  _bootId = esp_random();
  loadAuthConfig();

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;
  config.stack_size = 8192;
  config.max_uri_handlers = 18;
  config.max_open_sockets = 5;
  config.lru_purge_enable = true;
  config.recv_wait_timeout = 10;
  config.send_wait_timeout = 10;
  config.global_user_ctx = this;
  config.global_user_ctx_free_fn = [](void*) {};
#if DEBUG_HTTP_SERVER == 1
  config.open_fn = [](httpd_handle_t, int sockfd) -> esp_err_t {
    Serial.printf("[HTTP %lums] ACCEPT fd=%d\n", millis(), sockfd);
    return ESP_OK;
  };
#endif

  if (httpd_start(&_server, &config) != ESP_OK) {
    Serial.println("Failed to start Settings HTTP server on port 80");
    return;
  }

  registerUri("/", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->runLogged(req, "GET /", &SettingsModule::handleMenu);
  });
  registerUri("/info", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->runLogged(req, "GET /info", &SettingsModule::handleInfo);
  });
  registerUri("/settings", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->runLogged(req, "GET /settings", &SettingsModule::handleRoot);
  });
  registerUri("/config", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->runLogged(req, "GET /config", &SettingsModule::handleRoot);
  });
  registerUri("/save", HTTP_POST, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->runLogged(req, "POST /save", &SettingsModule::handleSave);
  });
  registerUri("/saved", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->runLogged(req, "GET /saved", &SettingsModule::handleSaved);
  });
  registerUri("/factory-reset", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "GET /factory-reset", &SettingsModule::handleFactoryResetConfirm);
  });
  registerUri("/factory-reset", HTTP_POST, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "POST /factory-reset", &SettingsModule::handleFactoryReset);
  });
  registerUri("/restart", HTTP_POST, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "POST /restart", &SettingsModule::handleRestart);
  });
  registerUri("/restarted", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "GET /restarted", &SettingsModule::handleRestarted);
  });
  registerUri("/update", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "GET /update", &SettingsModule::handleUpdateForm);
  });
  registerUri("/update", HTTP_POST, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "POST /update", &SettingsModule::handleUpdateUpload);
  });
  registerUri("/favicon.ico", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)
      ->runLogged(req, "GET /favicon.ico", &SettingsModule::handleFavicon);
  });
  registerUri("/ping", HTTP_GET, [](httpd_req_t* req) {
    return static_cast<SettingsModule*>(req->user_ctx)->handlePing(req);
  });

  httpd_register_err_handler(_server, HTTPD_404_NOT_FOUND, [](httpd_req_t* req, httpd_err_code_t) {
    auto* self = static_cast<SettingsModule*>(httpd_get_global_user_ctx(req->handle));
    return self->runLogged(req, "NOT_FOUND", &SettingsModule::handleNotFound);
  });

  Serial.println("Settings HTTP server started on port 80");
}

void SettingsModule::loop() {}

void SettingsModule::loadAuthConfig() {
  char user[65] = "";
  char pw[65] = "";
  _preferences.begin(AuthSettingsSection::NVS_NAMESPACE, true);
  bool active = _preferences.getBool("active", false);
  _preferences.getBytes("user", user, sizeof(user) - 1);
  _preferences.getBytes("pw", pw, sizeof(pw) - 1);
  _preferences.end();

  if (active && user[0] != '\0' && pw[0] != '\0') {
    char credentials[132];
    int credLen = snprintf(credentials, sizeof(credentials), "%s:%s", user, pw);
    if (credLen > 0 && static_cast<size_t>(credLen) < sizeof(credentials)) {
      strcpy(_expectedAuthHeader, "Basic ");
      size_t outLen = 0;
      int rc = mbedtls_base64_encode(
        reinterpret_cast<unsigned char*>(_expectedAuthHeader + 6),
        sizeof(_expectedAuthHeader) - 6,
        &outLen,
        reinterpret_cast<const unsigned char*>(credentials),
        static_cast<size_t>(credLen));
      if (rc == 0) {
        _expectedAuthHeader[6 + outLen] = '\0';
        _authEnabled = true;
        return;
      }
    }
  }
  _authEnabled = false;
  _expectedAuthHeader[0] = '\0';
}

bool SettingsModule::checkAuth(httpd_req_t* req) {
  if (!_authEnabled) {
    return true;
  }
  char authBuf[192];
  size_t hdrLen = httpd_req_get_hdr_value_len(req, "Authorization");
  if (hdrLen > 0 && hdrLen < sizeof(authBuf)) {
    if (httpd_req_get_hdr_value_str(req, "Authorization", authBuf, sizeof(authBuf)) == ESP_OK) {
      if (strcmp(authBuf, _expectedAuthHeader) == 0) {
        return true;
      }
    }
  }
  httpd_resp_set_status(req, "401 Unauthorized");
  httpd_resp_set_type(req, "text/plain");
  httpd_resp_set_hdr(req, "Connection", "close");
  httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"Device Settings\"");
  httpd_resp_send(req, "Unauthorized", HTTPD_RESP_USE_STRLEN);
  return false;
}

esp_err_t SettingsModule::handleMenu(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <div id="menuContent">
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::deviceMenuTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <a class="btn" href="/info">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::infoBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    <a class="btn" href="/settings">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::settingsBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    <a class="btn" href="/update">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>)rawhtml");
#ifdef DOCUMENTATION_URL
  char docUrl[256];
  getDocumentationUrl(docUrl, sizeof(docUrl), lang);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <a class="btn" href=")rawhtml");
  HtmlChunkWriter::sendChunk(req, docUrl);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(" target="_blank" rel="noopener noreferrer">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::documentationBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>)rawhtml");
#endif
  HtmlChunkWriter::sendChunk(req, R"rawhtml(<a class="btn-secondary" href="/factory-reset">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    <form id="restartForm" action="/restart" method="POST">
      <button type="button" class="btn-secondary" onclick="if(confirm(')rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::restartConfirmQuestion(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(')){)rawhtml"
                 R"rawhtml(document.getElementById('menuContent').style.display='none';)rawhtml"
                 R"rawhtml(document.getElementById('restartingMsg').style.display='block';)rawhtml"
                 R"rawhtml(document.getElementById('restartForm').submit();}">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::restartDeviceBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</button>
    </form>
    </div>
    <div id="restartingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::restartingMsgTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>
      <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::restartingMsgText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    </div>
)rawhtml");
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleInfo(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::infoPageTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);

  for (size_t i = 0; i < _infoSectionCount; ++i) {
    if (_infoSections[i] != nullptr) {
      _infoSections[i]->renderHtml(req, lang);
    }
  }

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <a class="btn" href="/info">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::refreshBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    <a class="btn-secondary" href="/">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::backToMenuBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
)rawhtml");

  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleRoot(httpd_req_t* req) {
  Language lang = getLanguage();

  char deviceName[65] = "";
  _preferences.begin("sys", true);
  size_t devNameRead = _preferences.getBytes("name", deviceName, sizeof(deviceName) - 1);
  _preferences.end();
  if (devNameRead > 0) {
    deviceName[devNameRead] = '\0';
  } else {
    deviceName[0] = '\0';
  }

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <div id="settingsForm">
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::deviceSetupTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <form action="/save" method="POST" onsubmit=")rawhtml"
                 R"rawhtml(document.getElementById('settingsForm').style.display='none';)rawhtml"
                 R"rawhtml(document.getElementById('savingMsg').style.display='block';">
      <label for="sys_name">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::deviceNameLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="sys_name" name="sys_name" value=")rawhtml");
  HtmlChunkWriter::sendEscaped(req, deviceName);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">

      <label for="sys_lang">)rawhtml");

  HtmlChunkWriter::sendChunk(req, Messages::languageLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <select id="sys_lang" name="sys_lang">
        <option value="0")rawhtml");
  if (lang == Language::EN) {
    HtmlChunkWriter::sendChunk(req, " selected");
  }
  HtmlChunkWriter::sendChunk(req, R"rawhtml(>English</option>
        <option value="1")rawhtml");
  if (lang == Language::HU) {
    HtmlChunkWriter::sendChunk(req, " selected");
  }
  HtmlChunkWriter::sendChunk(req, R"rawhtml(>Magyar</option>
      </select>)rawhtml");

  for (size_t i = 0; i < _sectionCount; ++i) {
    if (_sections[i] != nullptr) {
      _sections[i]->renderHtml(req, lang);
    }
  }

  HtmlChunkWriter::sendChunk(req, R"rawhtml(

      <button type="submit">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::saveAndRestartBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</button>
    </form>
    <a class="btn-secondary" href="/">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::backToMenuBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    </div>
    <div id="savingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::savingMsgTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>
      <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::savingMsgText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    </div>
)rawhtml");
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

bool SettingsModule::readPostBody(httpd_req_t* req, char* buf, size_t bufSize) {
  if (req->content_len >= bufSize) {
    return false;
  }

  size_t totalLen = req->content_len;
  size_t received = 0;
  uint8_t timeouts = 0;
  while (received < totalLen) {
    int ret = httpd_req_recv(req, buf + received, totalLen - received);
    if (ret <= 0) {
      if (ret == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= 1) {
        continue;
      }
      return false;
    }
    timeouts = 0;
    received += static_cast<size_t>(ret);
  }
  buf[received] = '\0';
  return true;
}

esp_err_t SettingsModule::handleSave(httpd_req_t* req) {
  if (!readPostBody(req, _postBuf, sizeof(_postBuf))) {
    httpd_resp_set_hdr(req, "Connection", "close");
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid or oversized form data");
  }

  HttpFormParser form;
  form.parse(_postBuf);

  _preferences.begin("sys", false);
  if (form.hasArg("sys_name")) {
    const char* sysName = form.getArg("sys_name");
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "name", sysName);
  }
  if (form.hasArg("sys_lang")) {
    uint8_t selectedLang = static_cast<uint8_t>(atoi(form.getArg("sys_lang")));
    PreferencesUpdater::putUCharIfChanged(_preferences, "lang", selectedLang);
  }
  _preferences.end();

  for (size_t i = 0; i < _sectionCount; ++i) {
    if (_sections[i] != nullptr) {
      _sections[i]->save(form);
    }
  }

  Language lang = getLanguage();
  esp_err_t res = sendRestartWaitPage(
    req, Messages::savingMsgTitle(lang), Messages::savingMsgText(lang), "/saved");
  scheduleRestart();
  return res;
}

esp_err_t SettingsModule::handleSaved(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::settingsSavedTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::deviceRestartedText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    <a class="btn" href="/settings">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::refreshBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    <a class="btn-secondary" href="/">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::backToMenuBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
)rawhtml");
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleFactoryResetConfirm(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetConfirmTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetConfirmText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    <form id="factoryResetForm" action="/factory-reset" method="POST">
      <button type="button" class="btn-danger" onclick="if(confirm(')rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetConfirmQuestion(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(')){document.getElementById('factoryResetForm').submit();}">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</button>
    </form>
    <a class="btn-secondary" href="/">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::backToMenuBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
)rawhtml");
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleFactoryReset(httpd_req_t* req) {
  Language lang = getLanguage();
  _factoryResetModule.factoryReset();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetCompleteTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetCompleteText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::factoryResetApNotice(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
)rawhtml");
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);

  scheduleRestart();
  return ESP_OK;
}

esp_err_t SettingsModule::handleRestart(httpd_req_t* req) {
  Language lang = getLanguage();
  esp_err_t res = sendRestartWaitPage(
    req, Messages::restartingMsgTitle(lang), Messages::restartingMsgText(lang), "/restarted");
  scheduleRestart();
  return res;
}

esp_err_t SettingsModule::handleRestarted(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::deviceRestartedTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <a class="btn-secondary" href="/">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::backToMenuBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
)rawhtml");
  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleUpdateForm(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  HtmlChunkWriter::sendChunk(req, PAGE_HEAD);

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <div id="updateContent">
      <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaPageTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <form id="uploadForm" onsubmit="uploadOta(event)">
        <label>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaSelectFileLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
        <input type="file" id="otaFile" name="update" accept=".bin" required style="margin-bottom: 16px;">
        <button type="submit" class="btn">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaUploadBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</button>
      </form>
      <a class="btn-secondary" href="/" style="margin-top: 12px;">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::backToMenuBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    </div>
    <div id="uploadingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaUpdatingTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaUpdatingText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    </div>
    <div id="otaSuccessMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaSuccessTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaSuccessText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
    </div>
    <div id="otaFailedMsg" style="display:none;text-align:center;">
      <h2 style="color:#e74c3c;">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaFailedTitle(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaFailedText(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</p>
      <a class="btn" href="/update">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::otaTryAgainBtn(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</a>
    </div>)rawhtml");
  sendRebootPollScript(req, "/", false);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
    <script>
      async function uploadOta(e) {
        e.preventDefault();
        var f = document.getElementById('otaFile').files[0];
        if (!f) return;
        document.getElementById('updateContent').style.display = 'none';
        document.getElementById('uploadingMsg').style.display = 'block';
        try {
          var r = await fetch('/update', {
            method: 'POST',
            headers: { 'Content-Type': 'application/octet-stream' },
            body: f
          });
          document.getElementById('uploadingMsg').style.display = 'none';
          if (r.ok) {
            document.getElementById('otaSuccessMsg').style.display = 'block';
            setTimeout(waitReboot, 1500);
          } else {
            document.getElementById('otaFailedMsg').style.display = 'block';
          }
        } catch (err) {
          document.getElementById('uploadingMsg').style.display = 'none';
          document.getElementById('otaFailedMsg').style.display = 'block';
        }
      }
    </script>
)rawhtml");

  HtmlChunkWriter::sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleUpdateUpload(httpd_req_t* req) {
  size_t totalLen = req->content_len;
  Serial.printf("OTA Update Start: %u B\n", static_cast<unsigned int>(totalLen));

  bool ok = (totalLen > 0) && Update.begin(totalLen);
  if (!ok) {
    Update.printError(Serial);
  }

  uint8_t buf[1024];
  size_t remaining = totalLen;
  uint8_t timeouts = 0;
  while (remaining > 0) {
    size_t toRead = (remaining < sizeof(buf)) ? remaining : sizeof(buf);
    int ret = httpd_req_recv(req, reinterpret_cast<char*>(buf), toRead);
    if (ret <= 0) {
      if (ret == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= 1) {
        continue;
      }
      if (ok) {
        Update.abort();
      }
      Serial.println("OTA Update Aborted");
      return ESP_FAIL;
    }
    timeouts = 0;

    if (ok) {
      if (Update.write(buf, static_cast<size_t>(ret)) != static_cast<size_t>(ret)) {
        Update.printError(Serial);
        Update.abort();
        ok = false;
      }
    }
    remaining -= static_cast<size_t>(ret);
  }

  if (ok) {
    if (Update.end(true)) {
      Serial.printf("OTA Update Success: %u B\n", static_cast<unsigned int>(totalLen));
    } else {
      Update.printError(Serial);
      ok = false;
    }
  }

  bool success = ok && !Update.hasError();
  httpd_resp_set_type(req, "text/plain");
  httpd_resp_set_hdr(req, "Connection", "close");
  if (success) {
    esp_err_t res = httpd_resp_send(req, "OK", HTTPD_RESP_USE_STRLEN);
    scheduleRestart();
    return res;
  }

  httpd_resp_set_status(req, "500 Internal Server Error");
  return httpd_resp_send(req, "FAIL", HTTPD_RESP_USE_STRLEN);
}

esp_err_t SettingsModule::handlePing(httpd_req_t* req) {
  char bootIdHex[16];
  snprintf(bootIdHex, sizeof(bootIdHex), "%08lx", static_cast<unsigned long>(_bootId));
  httpd_resp_set_type(req, "text/plain");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "Connection", "close");
  return httpd_resp_send(req, bootIdHex, HTTPD_RESP_USE_STRLEN);
}

esp_err_t SettingsModule::handleFavicon(httpd_req_t* req) {
  httpd_resp_set_status(req, "204 No Content");
  httpd_resp_set_hdr(req, "Connection", "close");
  return httpd_resp_send(req, nullptr, 0);
}

esp_err_t SettingsModule::handleNotFound(httpd_req_t* req) {
#if DEBUG_HTTP_SERVER == 1
  Serial.printf("[HTTP %lums] NOT_FOUND uri=%s\n", millis(), req->uri);
#endif
  return handleMenu(req);
}

#ifdef DOCUMENTATION_URL
void SettingsModule::getDocumentationUrl(char* outBuf, size_t bufSize, Language lang) {
  const char* rawUrl = DOCUMENTATION_URL;
  const char* placeholder = strstr(rawUrl, "{LANG}");
  if (placeholder != nullptr) {
    size_t prefixLen = placeholder - rawUrl;
    const char* langCode = Messages::languageCode(lang);
    const char* suffix = placeholder + 6; // strlen("{LANG}")
    snprintf(outBuf, bufSize, "%.*s%s%s", static_cast<int>(prefixLen), rawUrl, langCode, suffix);
  } else {
    snprintf(outBuf, bufSize, "%s", rawUrl);
  }
}
#endif
