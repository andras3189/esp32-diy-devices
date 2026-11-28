#include "SettingsModule.h"
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_system.h>
#include <nvs_flash.h>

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

static int hexDigitToInt(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}

static void urlDecodeInPlace(char* str) {
  char* src = str;
  char* dst = str;
  while (*src != '\0') {
    if (*src == '+') {
      *dst++ = ' ';
      src++;
    } else if (*src == '%' && src[1] != '\0' && src[2] != '\0') {
      int hi = hexDigitToInt(src[1]);
      int lo = hexDigitToInt(src[2]);
      if (hi >= 0 && lo >= 0) {
        *dst++ = static_cast<char>((hi << 4) | lo);
        src += 3;
      } else {
        *dst++ = *src++;
      }
    } else {
      *dst++ = *src++;
    }
  }
  *dst = '\0';
}

SettingsModule::SettingsModule(FactoryResetModule& factoryResetModule)
  : _factoryResetModule(factoryResetModule) {}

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

void SettingsModule::sendChunk(httpd_req_t* req, const char* str) {
  if (str != nullptr && str[0] != '\0') {
    httpd_resp_sendstr_chunk(req, str);
  }
}

void SettingsModule::endHtmlResponse(httpd_req_t* req) {
  httpd_resp_send_chunk(req, nullptr, 0);
}

void SettingsModule::sendValue(httpd_req_t* req, const char* value) {
  sendChunk(req, value);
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

esp_err_t SettingsModule::sendRestartWaitPage(
  httpd_req_t* req, const char* title, const char* text, const char* targetUrl) {
  char bootIdHex[16];
  snprintf(bootIdHex, sizeof(bootIdHex), "%08lx", static_cast<unsigned long>(_bootId));

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <div style="text-align:center;">
      <h2>)rawhtml");
  sendChunk(req, title);
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  sendChunk(req, text);
  sendChunk(req, R"rawhtml(</p>
    </div>
    <script>
      (function() {
        var prevBoot = ')rawhtml");
  sendChunk(req, bootIdHex);
  sendChunk(req, R"rawhtml(';
        function poll() {
          var xhr = new XMLHttpRequest();
          xhr.open('GET', '/ping?t=' + Date.now(), true);
          xhr.timeout = 1000;
          xhr.onload = function() {
            if (xhr.status === 200 && xhr.responseText && xhr.responseText !== prevBoot) {
              window.location.replace(')rawhtml");
  sendChunk(req, targetUrl);
  sendChunk(req, R"rawhtml(');
              return;
            }
            setTimeout(poll, 1000);
          };
          xhr.onerror = function() { setTimeout(poll, 1000); };
          xhr.ontimeout = function() { setTimeout(poll, 1000); };
          xhr.send();
        }
        setTimeout(poll, 1500);
      })();
    </script>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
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

  sendChunk(req, R"rawhtml(<div class="device-name">)rawhtml");
  if (deviceName[0] != '\0') {
    sendValue(req, deviceName);
#ifdef DEVICE_MODEL
    sendChunk(req, " | ");
    sendValue(req, DEVICE_MODEL);
#endif
  } else {
#ifdef DEVICE_MODEL
    sendValue(req, DEVICE_MODEL);
#endif
  }
  sendChunk(req, R"rawhtml(</div>)rawhtml");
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
  unsigned long startMs = millis();
  int fd = httpd_req_to_sockfd(req);
  Serial.printf("[HTTP %lums] START  %s (fd=%d)\n", startMs, label, fd);

  esp_err_t res = (this->*handler)(req);

  unsigned long endMs = millis();
  Serial.printf("[HTTP %lums] END    %s (fd=%d, handler_took=%lums)\n", endMs, label, fd, endMs - startMs);
  return res;
}

void SettingsModule::setup() {
  _bootId = esp_random();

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
  config.open_fn = [](httpd_handle_t, int sockfd) -> esp_err_t {
    Serial.printf("[HTTP %lums] ACCEPT fd=%d\n", millis(), sockfd);
    return ESP_OK;
  };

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

esp_err_t SettingsModule::handleMenu(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <div id="menuContent">
    <h2>)rawhtml");
  sendChunk(req, Messages::deviceMenuTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
    <a class="btn" href="/info">)rawhtml");
  sendChunk(req, Messages::infoBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    <a class="btn" href="/settings">)rawhtml");
  sendChunk(req, Messages::settingsBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    <a class="btn" href="/update">)rawhtml");
  sendChunk(req, Messages::otaBtn(lang));
  sendChunk(req, R"rawhtml(</a>)rawhtml");
#ifdef DOCUMENTATION_URL
  char docUrl[256];
  getDocumentationUrl(docUrl, sizeof(docUrl), lang);
  sendChunk(req, R"rawhtml(
    <a class="btn" href=")rawhtml");
  sendChunk(req, docUrl);
  sendChunk(req, R"rawhtml(" target="_blank" rel="noopener noreferrer">)rawhtml");
  sendChunk(req, Messages::documentationBtn(lang));
  sendChunk(req, R"rawhtml(</a>)rawhtml");
#endif
  sendChunk(req, R"rawhtml(<a class="btn-secondary" href="/factory-reset">)rawhtml");
  sendChunk(req, Messages::factoryResetBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    <form id="restartForm" action="/restart" method="POST">
      <button type="button" class="btn-secondary" onclick="if(confirm(')rawhtml");
  sendChunk(req, Messages::restartConfirmQuestion(lang));
  sendChunk(req, R"rawhtml(')){)rawhtml"
                 R"rawhtml(document.getElementById('menuContent').style.display='none';)rawhtml"
                 R"rawhtml(document.getElementById('restartingMsg').style.display='block';)rawhtml"
                 R"rawhtml(document.getElementById('restartForm').submit();}">)rawhtml");
  sendChunk(req, Messages::restartDeviceBtn(lang));
  sendChunk(req, R"rawhtml(</button>
    </form>
    </div>
    <div id="restartingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  sendChunk(req, Messages::restartingMsgTitle(lang));
  sendChunk(req, R"rawhtml(</h2>
      <p>)rawhtml");
  sendChunk(req, Messages::restartingMsgText(lang));
  sendChunk(req, R"rawhtml(</p>
    </div>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleInfo(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);

  sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  sendChunk(req, Messages::infoPageTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);

  auto sendRow = [this, req](const char* label, const char* val) {
    sendChunk(req, R"rawhtml(<div class="info-row"><span class="info-label">)rawhtml");
    sendChunk(req, label);
    sendChunk(req, R"rawhtml(</span><span class="info-val">)rawhtml");
    sendChunk(req, val);
    sendChunk(req, R"rawhtml(</span></div>)rawhtml");
  };

  char buf[128];

  // 1. System & CPU
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::systemCpuHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  char deviceNameInfo[65] = "";
  _preferences.begin("sys", true);
  size_t devNameReadInfo = _preferences.getBytes("name", deviceNameInfo, sizeof(deviceNameInfo) - 1);
  _preferences.end();
  if (devNameReadInfo > 0) {
    deviceNameInfo[devNameReadInfo] = '\0';
  } else {
    deviceNameInfo[0] = '\0';
  }

  sendRow(Messages::deviceNameLabel(lang), deviceNameInfo[0] != '\0' ? deviceNameInfo : "N/A");
#ifdef DEVICE_MODEL
  sendRow(Messages::deviceModelLabel(lang), DEVICE_MODEL);
#endif

  snprintf(buf, sizeof(buf), "%s r%u (%uc)", ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores());
  sendRow(Messages::chipModelLabel(lang), buf);

  float chipTemp = temperatureRead();
  if (isnan(chipTemp) || chipTemp < -40.0f || chipTemp > 150.0f) {
    sendRow(Messages::chipTempLabel(lang), "N/A");
  } else {
    snprintf(buf, sizeof(buf), "%.1f &deg;C", chipTemp);
    sendRow(Messages::chipTempLabel(lang), buf);
  }

  snprintf(buf, sizeof(buf), "%u MHz", ESP.getCpuFreqMHz());
  sendRow(Messages::cpuFreqLabel(lang), buf);

  sendRow(Messages::sdkVersionLabel(lang), ESP.getSdkVersion());
#ifdef FIRMWARE_VERSION
  sendRow(Messages::firmwareVersionLabel(lang), FIRMWARE_VERSION);
#endif

  // Uptime
  uint64_t sec = esp_timer_get_time() / 1000000ULL;
  uint32_t days = sec / 86400ULL;
  sec %= 86400ULL;
  uint32_t hours = sec / 3600ULL;
  sec %= 3600ULL;
  uint32_t mins = sec / 60ULL;
  uint32_t secs = sec % 60ULL;
  if (days > 0) {
    snprintf(buf, sizeof(buf), "%ud %02uh %02um %02us", days, hours, mins, secs);
  } else {
    snprintf(buf, sizeof(buf), "%02uh %02um %02us", hours, mins, secs);
  }
  sendRow(Messages::uptimeLabel(lang), buf);

  // System Time (if NTP synchronized)
  time_t now = time(nullptr);
  if (now > 1600000000) {
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    char timeBuf[64];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &timeinfo);
    sendRow(Messages::systemTimeLabel(lang), timeBuf);
  }

  // Reset reason
  esp_reset_reason_t resetReason = esp_reset_reason();
  sendRow(Messages::resetReasonLabel(lang), Messages::resetReasonText(resetReason, lang));

  // Cycle count
  snprintf(buf, sizeof(buf), "%u", ESP.getCycleCount());
  sendRow(Messages::cycleCountLabel(lang), buf);

  // 2. Memory (SRAM / Heap)
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::memoryHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getHeapSize(), ESP.getHeapSize() / 1024.0);
  sendRow(Messages::totalHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getFreeHeap(), ESP.getFreeHeap() / 1024.0);
  sendRow(Messages::freeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getMinFreeHeap(), ESP.getMinFreeHeap() / 1024.0);
  sendRow(Messages::minFreeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getMaxAllocHeap(), ESP.getMaxAllocHeap() / 1024.0);
  sendRow(Messages::maxAllocHeapLabel(lang), buf);

  // 3. PSRAM
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::psramHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  if (psramFound()) {
    sendRow(Messages::psramStatusLabel(lang), Messages::presentText(lang));

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getPsramSize(), ESP.getPsramSize() / (1024.0 * 1024.0));
    sendRow(Messages::totalPsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getFreePsram(), ESP.getFreePsram() / (1024.0 * 1024.0));
    sendRow(Messages::freePsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getMinFreePsram(), ESP.getMinFreePsram() / (1024.0 * 1024.0));
    sendRow(Messages::minFreePsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getMaxAllocPsram(), ESP.getMaxAllocPsram() / (1024.0 * 1024.0));
    sendRow(Messages::maxAllocPsramLabel(lang), buf);
  } else {
    sendRow(Messages::psramStatusLabel(lang), Messages::notPresentText(lang));
  }

  // 4. Flash & Filesystem
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::flashFilesystemHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  snprintf(buf, sizeof(buf), "%.2f MB", ESP.getFlashChipSize() / (1024.0 * 1024.0));
  sendRow(Messages::flashSizeLabel(lang), buf);

  const char* modeStr = (ESP.getFlashChipMode() == FM_QIO) ? "QIO" :
                        (ESP.getFlashChipMode() == FM_QOUT) ? "QOUT" :
                        (ESP.getFlashChipMode() == FM_DIO) ? "DIO" :
                        (ESP.getFlashChipMode() == FM_DOUT) ? "DOUT" : "UNKNOWN";
  snprintf(buf, sizeof(buf), "%u MHz (%s)", ESP.getFlashChipSpeed() / 1000000, modeStr);
  sendRow(Messages::flashSpeedLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getSketchSize(), ESP.getSketchSize() / 1024.0);
  sendRow(Messages::sketchSizeLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getFreeSketchSpace(), ESP.getFreeSketchSpace() / 1024.0);
  sendRow(Messages::freeSketchSpaceLabel(lang), buf);

  sendRow(Messages::sketchMd5Label(lang), ESP.getSketchMD5().c_str());

  if (LittleFS.begin(true)) {
    size_t totalSpiffs = LittleFS.totalBytes();
    size_t usedSpiffs = LittleFS.usedBytes();
    size_t freeSpiffs = (totalSpiffs > usedSpiffs) ? (totalSpiffs - usedSpiffs) : 0;
    float usedPct = (totalSpiffs > 0) ? (usedSpiffs * 100.0 / totalSpiffs) : 0.0;

    snprintf(buf, sizeof(buf), "%u B (%.1f KB)", totalSpiffs, totalSpiffs / 1024.0);
    sendRow(Messages::spiffsTotalLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f%%)", usedSpiffs, usedPct);
    sendRow(Messages::spiffsUsedLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f KB)", freeSpiffs, freeSpiffs / 1024.0);
    sendRow(Messages::spiffsFreeLabel(lang), buf);
  }

  // 5. Wi-Fi Information
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::wifiInfoHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  wifi_mode_t mode = WiFi.getMode();
  const char* modeText = (mode == WIFI_STA) ? "STA (Station)" :
                         (mode == WIFI_AP) ? "AP (Access Point)" :
                         (mode == WIFI_AP_STA) ? "AP + STA" : "OFF";
  sendRow(Messages::wifiModeLabel(lang), modeText);

  auto formatIp = [](char* out, size_t outSize, const IPAddress& ip) {
    snprintf(out, outSize, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  };

  if (mode == WIFI_STA || mode == WIFI_AP_STA) {
    bool connected = (WiFi.status() == WL_CONNECTED);
    sendRow(Messages::wifiStatusLabel(lang), connected ? "Connected" : "Disconnected");

    if (connected) {
      sendRow(Messages::wifiSsidLabel(lang), WiFi.SSID().c_str());

      int rssi = WiFi.RSSI();
      int quality = 0;
      if (rssi <= -100) {
        quality = 0;
      } else if (rssi >= -50) {
        quality = 100;
      } else {
        quality = 2 * (rssi + 100);
      }

      snprintf(buf, sizeof(buf), "%d dBm (%d%%)", rssi, quality);
      sendRow(Messages::rssiLabel(lang), buf);

      formatIp(buf, sizeof(buf), WiFi.localIP());
      sendRow(Messages::ipAddressLabel(lang), buf);
      formatIp(buf, sizeof(buf), WiFi.subnetMask());
      sendRow(Messages::subnetMaskLabel(lang), buf);
      formatIp(buf, sizeof(buf), WiFi.gatewayIP());
      sendRow(Messages::gatewayLabel(lang), buf);

      IPAddress dns1 = WiFi.dnsIP(0);
      if (dns1 != INADDR_NONE && dns1 != IPAddress(0, 0, 0, 0)) {
        formatIp(buf, sizeof(buf), dns1);
        sendRow(Messages::dns1Label(lang), buf);
      }
      IPAddress dns2 = WiFi.dnsIP(1);
      if (dns2 != INADDR_NONE && dns2 != IPAddress(0, 0, 0, 0)) {
        formatIp(buf, sizeof(buf), dns2);
        sendRow(Messages::dns2Label(lang), buf);
      }

      sendRow(Messages::macAddressLabel(lang), WiFi.macAddress().c_str());
      sendRow(Messages::bssidLabel(lang), WiFi.BSSIDstr().c_str());

      snprintf(buf, sizeof(buf), "%d", WiFi.channel());
      sendRow(Messages::channelLabel(lang), buf);

      sendRow(Messages::hostnameLabel(lang), WiFi.getHostname());
    }
  }

  if (mode == WIFI_AP || mode == WIFI_AP_STA) {
    sendRow(Messages::wifiSsidLabel(lang), WiFi.softAPSSID().c_str());
    formatIp(buf, sizeof(buf), WiFi.softAPIP());
    sendRow(Messages::ipAddressLabel(lang), buf);
    sendRow(Messages::macAddressLabel(lang), WiFi.softAPmacAddress().c_str());

    snprintf(buf, sizeof(buf), "%u", WiFi.softAPgetStationNum());
    sendRow(Messages::connectedClientsLabel(lang), buf);
  }

  sendChunk(req, R"rawhtml(
    <a class="btn" href="/info">)rawhtml");
  sendChunk(req, Messages::refreshBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    <a class="btn-secondary" href="/">)rawhtml");
  sendChunk(req, Messages::backToMenuBtn(lang));
  sendChunk(req, R"rawhtml(</a>
)rawhtml");

  sendChunk(req, PAGE_FOOTER);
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

  char wifiSsid[33] = "";
  char wifiPw[65] = "";
  char mqttBroker[65] = "";
  char mqttBaseTopic[65] = "";
  char mqttCommonBaseTopic[65] = "";
  char mqttClientId[65] = "";
  char mqttUser[65] = "";
  char mqttPassword[65] = "";

  _preferences.begin("wifi", true);
  _preferences.getBytes("ssid", wifiSsid, sizeof(wifiSsid) - 1);
  _preferences.getBytes("pw", wifiPw, sizeof(wifiPw) - 1);
  _preferences.end();

  _preferences.begin("mqtt", true);
  _preferences.getBytes("broker", mqttBroker, sizeof(mqttBroker) - 1);
  int mqttPort = _preferences.getInt("port", 1883);
  _preferences.getBytes("baseTopic", mqttBaseTopic, sizeof(mqttBaseTopic) - 1);
  _preferences.getBytes("cBaseTopic", mqttCommonBaseTopic, sizeof(mqttCommonBaseTopic) - 1);
  _preferences.getBytes("clientId", mqttClientId, sizeof(mqttClientId) - 1);
  _preferences.getBytes("user", mqttUser, sizeof(mqttUser) - 1);
  _preferences.getBytes("pw", mqttPassword, sizeof(mqttPassword) - 1);
  int mqttKeepAliveSeconds = _preferences.getInt("keepAliveSec", 30);
  int mqttBufferSize = _preferences.getInt("bufferSize", 512);
  bool active = _preferences.getBool("active", false);
  bool mqttSsl = _preferences.getBool("ssl", true);
  bool mqttSslInsecure = _preferences.getBool("sslInsecure", false);
  _preferences.end();

  char ntpServer1[65] = "pool.ntp.org";
  char ntpServer2[65] = "time.nist.gov";
  char ntpServer3[65] = "time.cloudflare.com";
  char ntpTimeZone[65] = "CET-1CEST,M3.5.0/2,M10.5.0/3";

  _preferences.begin("ntp", true);
  char ntpServer1Buf[65] = "";
  char ntpServer2Buf[65] = "";
  char ntpServer3Buf[65] = "";
  char ntpTimeZoneBuf[65] = "";
  size_t ntpServer1Read = _preferences.getBytes("server1", ntpServer1Buf, sizeof(ntpServer1Buf) - 1);
  size_t ntpServer2Read = _preferences.getBytes("server2", ntpServer2Buf, sizeof(ntpServer2Buf) - 1);
  size_t ntpServer3Read = _preferences.getBytes("server3", ntpServer3Buf, sizeof(ntpServer3Buf) - 1);
  size_t ntpTimeZoneRead = _preferences.getBytes("tz", ntpTimeZoneBuf, sizeof(ntpTimeZoneBuf) - 1);
  uint32_t ntpSyncInterval = _preferences.getUInt("syncInt", 15);
  _preferences.end();

  if (ntpServer1Read > 0) {
    strncpy(ntpServer1, ntpServer1Buf, sizeof(ntpServer1) - 1);
    ntpServer1[sizeof(ntpServer1) - 1] = '\0';
  }
  if (ntpServer2Read > 0) {
    strncpy(ntpServer2, ntpServer2Buf, sizeof(ntpServer2) - 1);
    ntpServer2[sizeof(ntpServer2) - 1] = '\0';
  }
  if (ntpServer3Read > 0) {
    strncpy(ntpServer3, ntpServer3Buf, sizeof(ntpServer3) - 1);
    ntpServer3[sizeof(ntpServer3) - 1] = '\0';
  }
  if (ntpTimeZoneRead > 0) {
    strncpy(ntpTimeZone, ntpTimeZoneBuf, sizeof(ntpTimeZone) - 1);
    ntpTimeZone[sizeof(ntpTimeZone) - 1] = '\0';
  }

#if AUDIO_SETTINGS_ENABLED == 1
  _preferences.begin("standardaudio", true);
#ifdef BOARD_HAS_PSRAM
  uint32_t defaultHostPrebufferMs = 2000;
  uint32_t defaultFilePrebufferMs = 500;
#else
  uint32_t defaultHostPrebufferMs = 500;
  uint32_t defaultFilePrebufferMs = 250;
#endif
  uint32_t audioHostPrebufferMs = _preferences.getUInt("hostPrebufferMs", defaultHostPrebufferMs);
  uint32_t audioFilePrebufferMs = _preferences.getUInt("filePrebufferMs", defaultFilePrebufferMs);
  _preferences.end();
#endif

  memset(_mqttCaCert, 0, sizeof(_mqttCaCert));
  if (LittleFS.begin(true) && LittleFS.exists("/mqtt_ca.crt")) {
    File certFile = LittleFS.open("/mqtt_ca.crt", "r");
    if (certFile) {
      size_t size = certFile.size();
      if (size >= sizeof(_mqttCaCert)) {
        size = sizeof(_mqttCaCert) - 1;
      }
      certFile.readBytes(_mqttCaCert, size);
      _mqttCaCert[size] = '\0';
      certFile.close();
    }
  }

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <div id="settingsForm">
    <h2>)rawhtml");
  sendChunk(req, Messages::deviceSetupTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
    <form action="/save" method="POST" onsubmit=")rawhtml"
                 R"rawhtml(document.getElementById('settingsForm').style.display='none';)rawhtml"
                 R"rawhtml(document.getElementById('savingMsg').style.display='block';">
      <label for="sys_name">)rawhtml");
  sendChunk(req, Messages::deviceNameLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="sys_name" name="sys_name" value=")rawhtml");
  sendValue(req, deviceName);
  sendChunk(req, R"rawhtml(">

      <label for="sys_lang">)rawhtml");

  sendChunk(req, Messages::languageLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <select id="sys_lang" name="sys_lang">
        <option value="0")rawhtml");
  if (lang == Language::EN) {
    sendChunk(req, " selected");
  }
  sendChunk(req, R"rawhtml(>English</option>
        <option value="1")rawhtml");
  if (lang == Language::HU) {
    sendChunk(req, " selected");
  }
  sendChunk(req, R"rawhtml(>Magyar</option>
      </select>

      <h3>)rawhtml");
  sendChunk(req, Messages::wifiHeader(lang));
  sendChunk(req, R"rawhtml(</h3>
      <label for="wifi_ssid">)rawhtml");
  sendChunk(req, Messages::wifiSsidLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="wifi_ssid" name="wifi_ssid" value=")rawhtml");

  sendValue(req, wifiSsid);
  sendChunk(req, R"rawhtml(" required>

      <label for="wifi_pw">)rawhtml");
  sendChunk(req, Messages::wifiPwLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="password" id="wifi_pw" name="wifi_pw" value="" placeholder=")rawhtml");

  sendValue(req, strlen(wifiPw) > 0 ? "********" : "");
  sendChunk(req, R"rawhtml(">

      <h3>)rawhtml");
  sendChunk(req, Messages::mqttHeader(lang));
  sendChunk(req, R"rawhtml(</h3>
      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_active" value="1")rawhtml");

  if (active) {
    sendChunk(req, " checked");
  }
  sendChunk(req, R"rawhtml(> )rawhtml");
  sendChunk(req, Messages::mqttActiveLabel(lang));
  sendChunk(req, R"rawhtml(
      </label>

      <label for="mqtt_broker">)rawhtml");
  sendChunk(req, Messages::mqttBrokerLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="mqtt_broker" name="mqtt_broker" value=")rawhtml");

  sendValue(req, mqttBroker);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_port">)rawhtml");
  sendChunk(req, Messages::mqttPortLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="number" id="mqtt_port" name="mqtt_port" value=")rawhtml");

  char numBuf[16];
  snprintf(numBuf, sizeof(numBuf), "%d", mqttPort);
  sendChunk(req, numBuf);

  sendChunk(req, R"rawhtml(">

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_ssl" value="1")rawhtml");

  if (mqttSsl) {
    sendChunk(req, " checked");
  }
  sendChunk(req, R"rawhtml(> )rawhtml");
  sendChunk(req, Messages::mqttSslLabel(lang));
  sendChunk(req, R"rawhtml(
      </label>

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_ssl_insecure" value="1")rawhtml");

  if (mqttSslInsecure) {
    sendChunk(req, " checked");
  }
  sendChunk(req, R"rawhtml(> )rawhtml");
  sendChunk(req, Messages::mqttSslInsecureLabel(lang));
  sendChunk(req, R"rawhtml(
      </label>

      <label for="mqtt_basetopic">)rawhtml");
  sendChunk(req, Messages::mqttBaseTopicLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="mqtt_basetopic" name="mqtt_basetopic" value=")rawhtml");

  sendValue(req, mqttBaseTopic);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_commonbasetopic">)rawhtml");
  sendChunk(req, Messages::mqttCommonBaseTopicLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="mqtt_commonbasetopic" name="mqtt_commonbasetopic" value=")rawhtml");

  sendValue(req, mqttCommonBaseTopic);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_clientid">)rawhtml");
  sendChunk(req, Messages::mqttClientIdLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="mqtt_clientid" name="mqtt_clientid" value=")rawhtml");

  sendValue(req, mqttClientId);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_user">)rawhtml");
  sendChunk(req, Messages::mqttUserLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="mqtt_user" name="mqtt_user" value=")rawhtml");

  sendValue(req, mqttUser);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_password">)rawhtml");
  sendChunk(req, Messages::mqttPasswordLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="password" id="mqtt_password" name="mqtt_password" value="" placeholder=")rawhtml");

  sendValue(req, strlen(mqttPassword) > 0 ? "********" : "");
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_keepalive">)rawhtml");
  sendChunk(req, Messages::mqttKeepAliveLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="number" id="mqtt_keepalive" name="mqtt_keepalive" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%d", mqttKeepAliveSeconds);
  sendChunk(req, numBuf);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_buffersize">)rawhtml");
  sendChunk(req, Messages::mqttBufferSizeLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="number" id="mqtt_buffersize" name="mqtt_buffersize" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%d", mqttBufferSize);
  sendChunk(req, numBuf);
  sendChunk(req, R"rawhtml(">

      <label for="mqtt_cert">)rawhtml");
  sendChunk(req, Messages::mqttCertLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <textarea id="mqtt_cert" name="mqtt_cert" rows="6" )rawhtml"
                 R"rawhtml(placeholder="-----BEGIN CERTIFICATE-----&#10;...&#10;-----END CERTIFICATE-----" )rawhtml"
                 R"rawhtml(style="width:100%;padding:10px;border-radius:6px;border:1px solid #333;)rawhtml"
                 R"rawhtml(background-color:#2c2c2c;color:#fff;box-sizing:border-box;)rawhtml"
                 R"rawhtml(font-family:monospace;font-size:12px;">)rawhtml");

  sendValue(req, _mqttCaCert);
  sendChunk(req, R"rawhtml(</textarea>

      <h3>)rawhtml");
  sendChunk(req, Messages::ntpHeader(lang));
  sendChunk(req, R"rawhtml(</h3>
      <label for="ntp_server1">)rawhtml");
  sendChunk(req, Messages::ntpServer1Label(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_server1" name="ntp_server1" value=")rawhtml");

  sendValue(req, ntpServer1);
  sendChunk(req, R"rawhtml(" required>

      <label for="ntp_server2">)rawhtml");
  sendChunk(req, Messages::ntpServer2Label(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_server2" name="ntp_server2" value=")rawhtml");

  sendValue(req, ntpServer2);
  sendChunk(req, R"rawhtml(" required>

      <label for="ntp_server3">)rawhtml");
  sendChunk(req, Messages::ntpServer3Label(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_server3" name="ntp_server3" value=")rawhtml");

  sendValue(req, ntpServer3);
  sendChunk(req, R"rawhtml(" required>

      <label for="ntp_timezone">)rawhtml");
  sendChunk(req, Messages::ntpTimezoneLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_timezone" name="ntp_timezone" value=")rawhtml");

  sendValue(req, ntpTimeZone);
  sendChunk(req, R"rawhtml(" required>

      <label for="ntp_sync_interval">)rawhtml");
  sendChunk(req, Messages::ntpSyncIntervalLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="number" id="ntp_sync_interval" name="ntp_sync_interval" min="1" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%u", ntpSyncInterval);
  sendChunk(req, numBuf);
  sendChunk(req, R"rawhtml(" required>)rawhtml");

#if AUDIO_SETTINGS_ENABLED == 1
  sendChunk(req, R"rawhtml(

      <h3>)rawhtml");
  sendChunk(req, Messages::audioHeader(lang));
  sendChunk(req, R"rawhtml(</h3>
      <label for="audio_file_prebuffer_size">)rawhtml");
  sendChunk(req, Messages::audioFilePrebufferSizeLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="number" id="audio_file_prebuffer_size" name="audio_file_prebuffer_size" min="0" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%u", audioFilePrebufferMs);
  sendChunk(req, numBuf);
  sendChunk(req, R"rawhtml(">

      <label for="audio_host_prebuffer_size">)rawhtml");
  sendChunk(req, Messages::audioHostPrebufferSizeLabel(lang));
  sendChunk(req, R"rawhtml(</label>
      <input type="number" id="audio_host_prebuffer_size" name="audio_host_prebuffer_size" min="0" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%u", audioHostPrebufferMs);
  sendChunk(req, numBuf);
  sendChunk(req, R"rawhtml(">)rawhtml");
#endif
  sendChunk(req, R"rawhtml(

      <button type="submit">)rawhtml");
  sendChunk(req, Messages::saveAndRestartBtn(lang));
  sendChunk(req, R"rawhtml(</button>
    </form>
    <a class="btn-secondary" href="/">)rawhtml");
  sendChunk(req, Messages::backToMenuBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    </div>
    <div id="savingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  sendChunk(req, Messages::savingMsgTitle(lang));
  sendChunk(req, R"rawhtml(</h2>
      <p>)rawhtml");
  sendChunk(req, Messages::savingMsgText(lang));
  sendChunk(req, R"rawhtml(</p>
    </div>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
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

size_t SettingsModule::parseUrlEncodedForm(char* body, FormField* fields, size_t maxFields) {
  size_t count = 0;
  char* cursor = body;

  while (cursor != nullptr && *cursor != '\0' && count < maxFields) {
    char* nextAmp = strchr(cursor, '&');
    if (nextAmp != nullptr) {
      *nextAmp = '\0';
    }

    char* eq = strchr(cursor, '=');
    if (eq != nullptr) {
      *eq = '\0';
      urlDecodeInPlace(cursor);
      urlDecodeInPlace(eq + 1);
      fields[count++] = {cursor, eq + 1};
    } else if (*cursor != '\0') {
      urlDecodeInPlace(cursor);
      fields[count++] = {cursor, ""};
    }

    cursor = (nextAmp != nullptr) ? (nextAmp + 1) : nullptr;
  }
  return count;
}

bool SettingsModule::hasFormArg(const FormField* fields, size_t count, const char* key) {
  for (size_t i = 0; i < count; i++) {
    if (strcmp(fields[i].key, key) == 0) {
      return true;
    }
  }
  return false;
}

const char* SettingsModule::getFormArg(const FormField* fields, size_t count, const char* key) {
  for (size_t i = 0; i < count; i++) {
    if (strcmp(fields[i].key, key) == 0) {
      return fields[i].value;
    }
  }
  return "";
}

esp_err_t SettingsModule::handleSave(httpd_req_t* req) {
  if (!readPostBody(req, _postBuf, sizeof(_postBuf))) {
    httpd_resp_set_hdr(req, "Connection", "close");
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid or oversized form data");
  }

  FormField fields[MAX_FORM_FIELDS];
  size_t fieldCount = parseUrlEncodedForm(_postBuf, fields, MAX_FORM_FIELDS);

  auto hasArg = [&fields, fieldCount](const char* key) {
    return hasFormArg(fields, fieldCount, key);
  };
  auto getArg = [&fields, fieldCount](const char* key) {
    return getFormArg(fields, fieldCount, key);
  };

  _preferences.begin("sys", false);
  if (hasArg("sys_name")) {
    const char* sysName = getArg("sys_name");
    _preferences.putBytes("name", sysName, strlen(sysName) + 1);
  }
  if (hasArg("sys_lang")) {
    uint8_t selectedLang = static_cast<uint8_t>(atoi(getArg("sys_lang")));
    _preferences.putUChar("lang", selectedLang);
  }
  _preferences.end();

  _preferences.begin("wifi", false);
  const char* wifiSsid = getArg("wifi_ssid");
  _preferences.putBytes("ssid", wifiSsid, strlen(wifiSsid) + 1);
  const char* wifiPw = getArg("wifi_pw");
  if (wifiPw[0] != '\0') {
    _preferences.putBytes("pw", wifiPw, strlen(wifiPw) + 1);
  }
  _preferences.end();

  _preferences.begin("mqtt", false);
  const char* mqttBroker = getArg("mqtt_broker");
  _preferences.putBytes("broker", mqttBroker, strlen(mqttBroker) + 1);

  int mqttPort = atoi(getArg("mqtt_port"));
  _preferences.putInt("port", mqttPort > 0 ? mqttPort : 1883);

  const char* mqttBaseTopic = getArg("mqtt_basetopic");
  _preferences.putBytes("baseTopic", mqttBaseTopic, strlen(mqttBaseTopic) + 1);
  const char* mqttCommonBaseTopic = getArg("mqtt_commonbasetopic");
  _preferences.putBytes("cBaseTopic", mqttCommonBaseTopic, strlen(mqttCommonBaseTopic) + 1);
  const char* mqttClientId = getArg("mqtt_clientid");
  _preferences.putBytes("clientId", mqttClientId, strlen(mqttClientId) + 1);
  const char* mqttUser = getArg("mqtt_user");
  _preferences.putBytes("user", mqttUser, strlen(mqttUser) + 1);
  const char* mqttPw = getArg("mqtt_password");
  if (mqttPw[0] != '\0') {
    _preferences.putBytes("pw", mqttPw, strlen(mqttPw) + 1);
  }

  int mqttKeepAlive = atoi(getArg("mqtt_keepalive"));
  _preferences.putInt("keepAliveSec", mqttKeepAlive > 0 ? mqttKeepAlive : 30);

  int mqttBufferSize = atoi(getArg("mqtt_buffersize"));
  _preferences.putInt("bufferSize", mqttBufferSize > 0 ? mqttBufferSize : 512);

  _preferences.putBool("active", hasArg("mqtt_active"));
  _preferences.putBool("ssl", hasArg("mqtt_ssl"));
  _preferences.putBool("sslInsecure", hasArg("mqtt_ssl_insecure"));
  _preferences.end();

  _preferences.begin("ntp", false);
  const char* ntp1 = getArg("ntp_server1");
  _preferences.putBytes("server1", ntp1, strlen(ntp1) + 1);
  const char* ntp2 = getArg("ntp_server2");
  _preferences.putBytes("server2", ntp2, strlen(ntp2) + 1);
  const char* ntp3 = getArg("ntp_server3");
  _preferences.putBytes("server3", ntp3, strlen(ntp3) + 1);
  const char* ntpTz = getArg("ntp_timezone");
  _preferences.putBytes("tz", ntpTz, strlen(ntpTz) + 1);
  if (hasArg("ntp_sync_interval")) {
    int syncInt = atoi(getArg("ntp_sync_interval"));
    _preferences.putUInt("syncInt", syncInt > 0 ? static_cast<uint32_t>(syncInt) : 15);
  }
  _preferences.end();

#if AUDIO_SETTINGS_ENABLED == 1
  _preferences.begin("standardaudio", false);

  if (hasArg("audio_file_prebuffer_size")) {
    const char* filePrebuf = getArg("audio_file_prebuffer_size");
    if (filePrebuf[0] != '\0') {
      long val = atol(filePrebuf);
      if (val >= 0) {
        _preferences.putUInt("filePrebufferMs", static_cast<uint32_t>(val));
      }
    } else {
      _preferences.remove("filePrebufferMs");
    }
  }

  if (hasArg("audio_host_prebuffer_size")) {
    const char* hostPrebuf = getArg("audio_host_prebuffer_size");
    if (hostPrebuf[0] != '\0') {
      long val = atol(hostPrebuf);
      if (val >= 0) {
        _preferences.putUInt("hostPrebufferMs", static_cast<uint32_t>(val));
      }
    } else {
      _preferences.remove("hostPrebufferMs");
    }
  }

  _preferences.end();
#endif

  if (LittleFS.begin(true)) {
    const char* cert = getArg("mqtt_cert");
    if (hasArg("mqtt_cert") && cert[0] != '\0') {
      File certFile = LittleFS.open("/mqtt_ca.crt", "w");
      if (certFile) {
        certFile.print(cert);
        certFile.close();
      }
    } else if (LittleFS.exists("/mqtt_ca.crt")) {
      LittleFS.remove("/mqtt_ca.crt");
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
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  sendChunk(req, Messages::settingsSavedTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
    <p>)rawhtml");
  sendChunk(req, Messages::deviceRestartedText(lang));
  sendChunk(req, R"rawhtml(</p>
    <a class="btn" href="/settings">)rawhtml");
  sendChunk(req, Messages::refreshBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    <a class="btn-secondary" href="/">)rawhtml");
  sendChunk(req, Messages::backToMenuBtn(lang));
  sendChunk(req, R"rawhtml(</a>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleFactoryResetConfirm(httpd_req_t* req) {
  Language lang = getLanguage();

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  sendChunk(req, Messages::factoryResetConfirmTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
    <p>)rawhtml");
  sendChunk(req, Messages::factoryResetConfirmText(lang));
  sendChunk(req, R"rawhtml(</p>
    <form id="factoryResetForm" action="/factory-reset" method="POST">
      <button type="button" class="btn-danger" onclick="if(confirm(')rawhtml");
  sendChunk(req, Messages::factoryResetConfirmQuestion(lang));
  sendChunk(req, R"rawhtml(')){document.getElementById('factoryResetForm').submit();}">)rawhtml");
  sendChunk(req, Messages::factoryResetBtn(lang));
  sendChunk(req, R"rawhtml(</button>
    </form>
    <a class="btn-secondary" href="/">)rawhtml");
  sendChunk(req, Messages::backToMenuBtn(lang));
  sendChunk(req, R"rawhtml(</a>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleFactoryReset(httpd_req_t* req) {
  Language lang = getLanguage();
  _factoryResetModule.factoryReset();

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  sendChunk(req, Messages::factoryResetCompleteTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
    <p>)rawhtml");
  sendChunk(req, Messages::factoryResetCompleteText(lang));
  sendChunk(req, R"rawhtml(</p>
    <p>)rawhtml");
  sendChunk(req, Messages::factoryResetApNotice(lang));
  sendChunk(req, R"rawhtml(</p>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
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
  sendChunk(req, PAGE_HEAD);
  sendChunk(req, R"rawhtml(
    <h2>)rawhtml");
  sendChunk(req, Messages::deviceRestartedTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
    <a class="btn-secondary" href="/">)rawhtml");
  sendChunk(req, Messages::backToMenuBtn(lang));
  sendChunk(req, R"rawhtml(</a>
)rawhtml");
  sendChunk(req, PAGE_FOOTER);
  endHtmlResponse(req);
  return ESP_OK;
}

esp_err_t SettingsModule::handleUpdateForm(httpd_req_t* req) {
  Language lang = getLanguage();
  char bootIdHex[16];
  snprintf(bootIdHex, sizeof(bootIdHex), "%08lx", static_cast<unsigned long>(_bootId));

  beginHtmlResponse(req);
  sendChunk(req, PAGE_HEAD);

  sendChunk(req, R"rawhtml(
    <div id="updateContent">
      <h2>)rawhtml");
  sendChunk(req, Messages::otaPageTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
      <form id="uploadForm" onsubmit="uploadOta(event)">
        <label>)rawhtml");
  sendChunk(req, Messages::otaSelectFileLabel(lang));
  sendChunk(req, R"rawhtml(</label>
        <input type="file" id="otaFile" name="update" accept=".bin" required style="margin-bottom: 16px;">
        <button type="submit" class="btn">)rawhtml");
  sendChunk(req, Messages::otaUploadBtn(lang));
  sendChunk(req, R"rawhtml(</button>
      </form>
      <a class="btn-secondary" href="/" style="margin-top: 12px;">)rawhtml");
  sendChunk(req, Messages::backToMenuBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    </div>
    <div id="uploadingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  sendChunk(req, Messages::otaUpdatingTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  sendChunk(req, Messages::otaUpdatingText(lang));
  sendChunk(req, R"rawhtml(</p>
    </div>
    <div id="otaSuccessMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  sendChunk(req, Messages::otaSuccessTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  sendChunk(req, Messages::otaSuccessText(lang));
  sendChunk(req, R"rawhtml(</p>
    </div>
    <div id="otaFailedMsg" style="display:none;text-align:center;">
      <h2 style="color:#e74c3c;">)rawhtml");
  sendChunk(req, Messages::otaFailedTitle(lang));
  sendChunk(req, R"rawhtml(</h2>)rawhtml");
  sendDeviceName(req);
  sendChunk(req, R"rawhtml(
      <p>)rawhtml");
  sendChunk(req, Messages::otaFailedText(lang));
  sendChunk(req, R"rawhtml(</p>
      <a class="btn" href="/update">)rawhtml");
  sendChunk(req, Messages::otaTryAgainBtn(lang));
  sendChunk(req, R"rawhtml(</a>
    </div>
    <script>
      var prevBoot = ')rawhtml");
  sendChunk(req, bootIdHex);
  sendChunk(req, R"rawhtml(';
      function waitReboot() {
        var xhr = new XMLHttpRequest();
        xhr.open('GET', '/ping?t=' + Date.now(), true);
        xhr.timeout = 1000;
        xhr.onload = function() {
          if (xhr.status === 200 && xhr.responseText && xhr.responseText !== prevBoot) {
            window.location.replace('/');
            return;
          }
          setTimeout(waitReboot, 1000);
        };
        xhr.onerror = function() { setTimeout(waitReboot, 1000); };
        xhr.ontimeout = function() { setTimeout(waitReboot, 1000); };
        xhr.send();
      }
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

  sendChunk(req, PAGE_FOOTER);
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
  Serial.printf("[HTTP %lums] NOT_FOUND uri=%s\n", millis(), req->uri);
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
