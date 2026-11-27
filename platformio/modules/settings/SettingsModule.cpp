#include "SettingsModule.h"
#include <LittleFS.h>
#include <nvs_flash.h>
#include <WiFi.h>
#include <esp_system.h>

static const char* PAGE_HEAD = R"rawhtml(<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Device Settings</title>
  <style>
    body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; background-color: #121212; color: #e0e0e0; margin: 0; padding: 20px; }
    .card { background-color: #1e1e1e; max-width: 450px; margin: 0 auto; padding: 24px; border-radius: 12px; box-shadow: 0 4px 16px rgba(0,0,0,0.5); }
    .device-name { text-align: center; color: #90caf9; font-size: 14px; font-weight: 500; margin-top: -6px; margin-bottom: 18px; word-break: break-all; }
    h2 { color: #4caf50; margin-top: 0; text-align: center; }
    h3 { color: #90caf9; border-bottom: 1px solid #333; padding-bottom: 6px; margin-top: 20px; }
    label { display: block; margin: 10px 0 4px 0; font-size: 14px; color: #b0bec5; }
    input[type=text], input[type=password], input[type=number], select { width: 100%; padding: 10px; border-radius: 6px; border: 1px solid #333; background-color: #2c2c2c; color: #fff; box-sizing: border-box; font-size: 14px; }
    input:focus, select:focus { outline: none; border-color: #4caf50; }
    button, a.btn, a.btn-secondary, a.btn-danger { display: block; width: 100%; padding: 12px; margin-top: 16px; border: none; border-radius: 6px; font-size: 16px; font-weight: bold; cursor: pointer; text-align: center; text-decoration: none; box-sizing: border-box; color: #fff; }
    button, a.btn { background-color: #4caf50; }
    button:hover, a.btn:hover { background-color: #45a049; }
    button.btn-secondary, a.btn-secondary { background-color: #555; }
    button.btn-secondary:hover, a.btn-secondary:hover { background-color: #666; }
    button.btn-danger, a.btn-danger { background-color: #c0392b; }
    button.btn-danger:hover, a.btn-danger:hover { background-color: #a93226; }
    .info-row { display: flex; justify-content: space-between; padding: 6px 0; border-bottom: 1px solid #2a2a2a; font-size: 14px; align-items: center; }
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

SettingsModule::SettingsModule(FactoryResetModule& factoryResetModule)
  : _server(80), _factoryResetModule(factoryResetModule) {}

Language SettingsModule::getLanguage() {
  _preferences.begin("sys", true);
  uint8_t lang = _preferences.getUChar("lang", static_cast<uint8_t>(DEFAULT_LANGUAGE));
  _preferences.end();
  return static_cast<Language>(lang);
}

void SettingsModule::sendDeviceName() {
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
    strncpy(deviceName, WiFi.getHostname(), sizeof(deviceName) - 1);
    deviceName[sizeof(deviceName) - 1] = '\0';
  }

  _server.sendContent(R"rawhtml(<div class="device-name">)rawhtml");
  if (deviceName[0] != '\0') {
    sendValue(deviceName);
#ifdef DEVICE_MODEL
    _server.sendContent(" | ");
    sendValue(DEVICE_MODEL);
#endif
  } else {
#ifdef DEVICE_MODEL
    sendValue(DEVICE_MODEL);
#endif
  }
  _server.sendContent(R"rawhtml(</div>)rawhtml");
}

void SettingsModule::setup() {
  _server.on("/", [this]() { runLogged("GET /", &SettingsModule::handleMenu); });
  _server.on("/info", [this]() { runLogged("GET /info", &SettingsModule::handleInfo); });
  _server.on("/settings", [this]() { runLogged("GET /settings", &SettingsModule::handleRoot); });
  _server.on("/config", [this]() { runLogged("GET /config", &SettingsModule::handleRoot); });
  _server.on("/save", HTTP_POST, [this]() { runLogged("POST /save", &SettingsModule::handleSave); });
  _server.on("/saved", [this]() { runLogged("GET /saved", &SettingsModule::handleSaved); });
  _server.on("/factory-reset", HTTP_GET, [this]() {
    runLogged("GET /factory-reset", &SettingsModule::handleFactoryResetConfirm);
  });
  _server.on("/factory-reset", HTTP_POST, [this]() {
    runLogged("POST /factory-reset", &SettingsModule::handleFactoryReset);
  });
  _server.on("/restart", HTTP_POST, [this]() { runLogged("POST /restart", &SettingsModule::handleRestart); });
  _server.on("/restarted", [this]() { runLogged("GET /restarted", &SettingsModule::handleRestarted); });
  _server.on("/update", HTTP_GET, [this]() { runLogged("GET /update", &SettingsModule::handleUpdateForm); });
  _server.on(
    "/update",
    HTTP_POST,
    [this]() { runLogged("POST /update", &SettingsModule::handleUpdateResponse); },
    [this]() { handleUpdateUpload(); });
  _server.on("/favicon.ico", [this]() { runLogged("GET /favicon.ico", &SettingsModule::handleFavicon); });
  _server.onNotFound([this]() { runLogged("NOT_FOUND", &SettingsModule::handleNotFound); });

  _server.begin();
  Serial.println("Settings WebServer started on port 80");
}

void SettingsModule::handleMenu() {
  Language lang = getLanguage();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <div id="menuContent">
    <h2>)rawhtml");
  _server.sendContent(Messages::deviceMenuTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
    <a class="btn" href="/info">)rawhtml");
  _server.sendContent(Messages::infoBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    <a class="btn" href="/settings">)rawhtml");
  _server.sendContent(Messages::settingsBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    <a class="btn" href="/update">)rawhtml");
  _server.sendContent(Messages::otaBtn(lang));
  _server.sendContent(R"rawhtml(</a>)rawhtml");
#ifdef DOCUMENTATION_URL
  char docUrl[256];
  getDocumentationUrl(docUrl, sizeof(docUrl), lang);
  _server.sendContent(R"rawhtml(
    <a class="btn" href=")rawhtml");
  _server.sendContent(docUrl);
  _server.sendContent(R"rawhtml(" target="_blank" rel="noopener noreferrer">)rawhtml");
  _server.sendContent(Messages::documentationBtn(lang));
  _server.sendContent(R"rawhtml(</a>)rawhtml");
#endif
  _server.sendContent(R"rawhtml(<a class="btn-secondary" href="/factory-reset">)rawhtml");
  _server.sendContent(Messages::factoryResetBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    <form id="restartForm" action="/restart" method="POST">
      <button type="button" class="btn-secondary" onclick="if(confirm(')rawhtml");
  _server.sendContent(Messages::restartConfirmQuestion(lang));
  _server.sendContent(R"rawhtml(')){document.getElementById('menuContent').style.display='none';document.getElementById('restartingMsg').style.display='block';document.getElementById('restartForm').submit();}">)rawhtml");
  _server.sendContent(Messages::restartDeviceBtn(lang));
  _server.sendContent(R"rawhtml(</button>
    </form>
    </div>
    <div id="restartingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  _server.sendContent(Messages::restartingMsgTitle(lang));
  _server.sendContent(R"rawhtml(</h2>
      <p>)rawhtml");
  _server.sendContent(Messages::restartingMsgText(lang));
  _server.sendContent(R"rawhtml(</p>
    </div>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleInfo() {
  Language lang = getLanguage();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);

  _server.sendContent(R"rawhtml(
    <h2>)rawhtml");
  _server.sendContent(Messages::infoPageTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();

  auto sendRow = [this](const char* label, const char* val) {
    _server.sendContent(R"rawhtml(<div class="info-row"><span class="info-label">)rawhtml");
    _server.sendContent(label);
    _server.sendContent(R"rawhtml(</span><span class="info-val">)rawhtml");
    _server.sendContent(val);
    _server.sendContent(R"rawhtml(</span></div>)rawhtml");
  };

  char buf[128];

  // 1. System & CPU
  _server.sendContent(R"rawhtml(<h3>)rawhtml");
  _server.sendContent(Messages::systemCpuHeader(lang));
  _server.sendContent(R"rawhtml(</h3>)rawhtml");

  char deviceNameInfo[65] = "";
  _preferences.begin("sys", true);
  size_t devNameReadInfo = _preferences.getBytes("name", deviceNameInfo, sizeof(deviceNameInfo) - 1);
  _preferences.end();
  if (devNameReadInfo > 0) deviceNameInfo[devNameReadInfo] = '\0';
  else deviceNameInfo[0] = '\0';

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
  _server.sendContent(R"rawhtml(<h3>)rawhtml");
  _server.sendContent(Messages::memoryHeader(lang));
  _server.sendContent(R"rawhtml(</h3>)rawhtml");

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getHeapSize(), ESP.getHeapSize() / 1024.0);
  sendRow(Messages::totalHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getFreeHeap(), ESP.getFreeHeap() / 1024.0);
  sendRow(Messages::freeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getMinFreeHeap(), ESP.getMinFreeHeap() / 1024.0);
  sendRow(Messages::minFreeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getMaxAllocHeap(), ESP.getMaxAllocHeap() / 1024.0);
  sendRow(Messages::maxAllocHeapLabel(lang), buf);

  // 3. PSRAM
  _server.sendContent(R"rawhtml(<h3>)rawhtml");
  _server.sendContent(Messages::psramHeader(lang));
  _server.sendContent(R"rawhtml(</h3>)rawhtml");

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
  _server.sendContent(R"rawhtml(<h3>)rawhtml");
  _server.sendContent(Messages::flashFilesystemHeader(lang));
  _server.sendContent(R"rawhtml(</h3>)rawhtml");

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
  _server.sendContent(R"rawhtml(<h3>)rawhtml");
  _server.sendContent(Messages::wifiInfoHeader(lang));
  _server.sendContent(R"rawhtml(</h3>)rawhtml");

  wifi_mode_t mode = WiFi.getMode();
  const char* modeText = (mode == WIFI_STA) ? "STA (Station)" :
                         (mode == WIFI_AP) ? "AP (Access Point)" :
                         (mode == WIFI_AP_STA) ? "AP + STA" : "OFF";
  sendRow(Messages::wifiModeLabel(lang), modeText);

  if (mode == WIFI_STA || mode == WIFI_AP_STA) {
    bool connected = (WiFi.status() == WL_CONNECTED);
    sendRow(Messages::wifiStatusLabel(lang), connected ? "Connected" : "Disconnected");

    if (connected) {
      sendRow(Messages::wifiSsidLabel(lang), WiFi.SSID().c_str());

      int rssi = WiFi.RSSI();
      int quality = 0;
      if (rssi <= -100) quality = 0;
      else if (rssi >= -50) quality = 100;
      else quality = 2 * (rssi + 100);

      snprintf(buf, sizeof(buf), "%d dBm (%d%%)", rssi, quality);
      sendRow(Messages::rssiLabel(lang), buf);

      sendRow(Messages::ipAddressLabel(lang), WiFi.localIP().toString().c_str());
      sendRow(Messages::subnetMaskLabel(lang), WiFi.subnetMask().toString().c_str());
      sendRow(Messages::gatewayLabel(lang), WiFi.gatewayIP().toString().c_str());

      IPAddress dns1 = WiFi.dnsIP(0);
      if (dns1 != INADDR_NONE && dns1 != IPAddress(0, 0, 0, 0)) {
        sendRow(Messages::dns1Label(lang), dns1.toString().c_str());
      }
      IPAddress dns2 = WiFi.dnsIP(1);
      if (dns2 != INADDR_NONE && dns2 != IPAddress(0, 0, 0, 0)) {
        sendRow(Messages::dns2Label(lang), dns2.toString().c_str());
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
    sendRow(Messages::ipAddressLabel(lang), WiFi.softAPIP().toString().c_str());
    sendRow(Messages::macAddressLabel(lang), WiFi.softAPmacAddress().c_str());

    snprintf(buf, sizeof(buf), "%u", WiFi.softAPgetStationNum());
    sendRow(Messages::connectedClientsLabel(lang), buf);
  }

  _server.sendContent(R"rawhtml(
    <a class="btn" href="/info">)rawhtml");
  _server.sendContent(Messages::refreshBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    <a class="btn-secondary" href="/">)rawhtml");
  _server.sendContent(Messages::backToMenuBtn(lang));
  _server.sendContent(R"rawhtml(</a>
)rawhtml");

  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::loop() {
  unsigned long beforeHandleMs = millis();
  _server.handleClient();
  unsigned long now = millis();

  auto client = _server.client();
  int fd = client.fd();

  if (fd >= 0) {
    uint16_t port = client.remotePort();
    if (_dbgClientFd != -1 && (fd != _dbgClientFd || port != _dbgClientPort)) {
      logClientClosed(beforeHandleMs);
    }
    if (_dbgClientFd == -1) {
      logClientAccepted(beforeHandleMs);
    }
  } else if (_dbgClientFd != -1) {
    logClientClosed(now);
  }
}

void SettingsModule::logClientAccepted(unsigned long now) {
  auto client = _server.client();
  _dbgClientFd = client.fd();
  _dbgClientPort = client.remotePort();
  _dbgAcceptMs = now;
  _dbgHandlerEndMs = 0;
  _dbgHandlerRan = false;
  IPAddress ip = client.remoteIP();
  Serial.printf(
    "[HTTP %lums] ACCEPT %u.%u.%u.%u:%u (fd=%d)\n",
    now, ip[0], ip[1], ip[2], ip[3], _dbgClientPort, _dbgClientFd);
}

void SettingsModule::logClientClosed(unsigned long now) {
  if (!_dbgHandlerRan) {
    Serial.printf(
      "[HTTP %lums] CLOSE  port=%u fd=%d WITHOUT REQUEST! Held server for %lums\n",
      now, _dbgClientPort, _dbgClientFd, now - _dbgAcceptMs);
  } else {
    Serial.printf(
      "[HTTP %lums] CLOSE  port=%u fd=%d (wait_close=%lums, total=%lums)\n",
      now, _dbgClientPort, _dbgClientFd, now - _dbgHandlerEndMs, now - _dbgAcceptMs);
  }
  _dbgClientFd = -1;
  _dbgClientPort = 0;
}

void SettingsModule::runLogged(const char* label, void (SettingsModule::*handler)()) {
  unsigned long startMs = millis();
  auto client = _server.client();
  int fd = client.fd();

  if (fd >= 0) {
    uint16_t port = client.remotePort();
    if (_dbgClientFd != -1 && (fd != _dbgClientFd || port != _dbgClientPort)) {
      logClientClosed(startMs);
    }
    if (_dbgClientFd == -1) {
      logClientAccepted(startMs);
    }
  }

  Serial.printf(
    "[HTTP %lums] START  %s (port=%u, wait_read=%lums)\n",
    startMs, label, _dbgClientPort, startMs - _dbgAcceptMs);

  (this->*handler)();

  unsigned long endMs = millis();
  _dbgHandlerEndMs = endMs;
  _dbgHandlerRan = true;
  Serial.printf(
    "[HTTP %lums] END    %s (port=%u, handler_took=%lums)\n",
    endMs, label, _dbgClientPort, endMs - startMs);
}

void SettingsModule::handleRoot() {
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

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");

  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <div id="settingsForm">
    <h2>)rawhtml");
  _server.sendContent(Messages::deviceSetupTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
    <form action="/save" method="POST" onsubmit="document.getElementById('settingsForm').style.display='none';document.getElementById('savingMsg').style.display='block';">
      <label for="sys_name">)rawhtml");
  _server.sendContent(Messages::deviceNameLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="sys_name" name="sys_name" value=")rawhtml");
  sendValue(deviceName);
  _server.sendContent(R"rawhtml(">

      <label for="sys_lang">)rawhtml");

  _server.sendContent(Messages::languageLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <select id="sys_lang" name="sys_lang">
        <option value="0")rawhtml");
  if (lang == Language::EN) _server.sendContent(" selected");
  _server.sendContent(R"rawhtml(>English</option>
        <option value="1")rawhtml");
  if (lang == Language::HU) _server.sendContent(" selected");
  _server.sendContent(R"rawhtml(>Magyar</option>
      </select>

      <h3>)rawhtml");
  _server.sendContent(Messages::wifiHeader(lang));
  _server.sendContent(R"rawhtml(</h3>
      <label for="wifi_ssid">)rawhtml");
  _server.sendContent(Messages::wifiSsidLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="wifi_ssid" name="wifi_ssid" value=")rawhtml");

  sendValue(wifiSsid);
  _server.sendContent(R"rawhtml(" required>

      <label for="wifi_pw">)rawhtml");
  _server.sendContent(Messages::wifiPwLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="password" id="wifi_pw" name="wifi_pw" value="" placeholder=")rawhtml");

  sendValue(strlen(wifiPw) > 0 ? "********" : "");
  _server.sendContent(R"rawhtml(">

      <h3>)rawhtml");
  _server.sendContent(Messages::mqttHeader(lang));
  _server.sendContent(R"rawhtml(</h3>
      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_active" value="1")rawhtml");

  if (active) _server.sendContent(" checked");
  _server.sendContent(R"rawhtml(> )rawhtml");
  _server.sendContent(Messages::mqttActiveLabel(lang));
  _server.sendContent(R"rawhtml(
      </label>

      <label for="mqtt_broker">)rawhtml");
  _server.sendContent(Messages::mqttBrokerLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="mqtt_broker" name="mqtt_broker" value=")rawhtml");

  sendValue(mqttBroker);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_port">)rawhtml");
  _server.sendContent(Messages::mqttPortLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="number" id="mqtt_port" name="mqtt_port" value=")rawhtml");

  char numBuf[16];
  snprintf(numBuf, sizeof(numBuf), "%d", mqttPort);
  _server.sendContent(numBuf);

  _server.sendContent(R"rawhtml(">

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_ssl" value="1")rawhtml");

  if (mqttSsl) _server.sendContent(" checked");
  _server.sendContent(R"rawhtml(> )rawhtml");
  _server.sendContent(Messages::mqttSslLabel(lang));
  _server.sendContent(R"rawhtml(
      </label>

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_ssl_insecure" value="1")rawhtml");

  if (mqttSslInsecure) _server.sendContent(" checked");
  _server.sendContent(R"rawhtml(> )rawhtml");
  _server.sendContent(Messages::mqttSslInsecureLabel(lang));
  _server.sendContent(R"rawhtml(
      </label>

      <label for="mqtt_basetopic">)rawhtml");
  _server.sendContent(Messages::mqttBaseTopicLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="mqtt_basetopic" name="mqtt_basetopic" value=")rawhtml");

  sendValue(mqttBaseTopic);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_commonbasetopic">)rawhtml");
  _server.sendContent(Messages::mqttCommonBaseTopicLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="mqtt_commonbasetopic" name="mqtt_commonbasetopic" value=")rawhtml");

  sendValue(mqttCommonBaseTopic);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_clientid">)rawhtml");
  _server.sendContent(Messages::mqttClientIdLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="mqtt_clientid" name="mqtt_clientid" value=")rawhtml");

  sendValue(mqttClientId);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_user">)rawhtml");
  _server.sendContent(Messages::mqttUserLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="mqtt_user" name="mqtt_user" value=")rawhtml");

  sendValue(mqttUser);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_password">)rawhtml");
  _server.sendContent(Messages::mqttPasswordLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="password" id="mqtt_password" name="mqtt_password" value="" placeholder=")rawhtml");

  sendValue(strlen(mqttPassword) > 0 ? "********" : "");
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_keepalive">)rawhtml");
  _server.sendContent(Messages::mqttKeepAliveLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="number" id="mqtt_keepalive" name="mqtt_keepalive" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%d", mqttKeepAliveSeconds);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_buffersize">)rawhtml");
  _server.sendContent(Messages::mqttBufferSizeLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="number" id="mqtt_buffersize" name="mqtt_buffersize" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%d", mqttBufferSize);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_cert">)rawhtml");
  _server.sendContent(Messages::mqttCertLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <textarea id="mqtt_cert" name="mqtt_cert" rows="6" placeholder="-----BEGIN CERTIFICATE-----&#10;...&#10;-----END CERTIFICATE-----" style="width:100%;padding:10px;border-radius:6px;border:1px solid #333;background-color:#2c2c2c;color:#fff;box-sizing:border-box;font-family:monospace;font-size:12px;">)rawhtml");

  sendValue(_mqttCaCert);
  _server.sendContent(R"rawhtml(</textarea>

      <h3>)rawhtml");
  _server.sendContent(Messages::ntpHeader(lang));
  _server.sendContent(R"rawhtml(</h3>
      <label for="ntp_server1">)rawhtml");
  _server.sendContent(Messages::ntpServer1Label(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="ntp_server1" name="ntp_server1" value=")rawhtml");

  sendValue(ntpServer1);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_server2">)rawhtml");
  _server.sendContent(Messages::ntpServer2Label(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="ntp_server2" name="ntp_server2" value=")rawhtml");

  sendValue(ntpServer2);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_server3">)rawhtml");
  _server.sendContent(Messages::ntpServer3Label(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="ntp_server3" name="ntp_server3" value=")rawhtml");

  sendValue(ntpServer3);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_timezone">)rawhtml");
  _server.sendContent(Messages::ntpTimezoneLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="text" id="ntp_timezone" name="ntp_timezone" value=")rawhtml");

  sendValue(ntpTimeZone);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_sync_interval">)rawhtml");
  _server.sendContent(Messages::ntpSyncIntervalLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="number" id="ntp_sync_interval" name="ntp_sync_interval" min="1" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%u", ntpSyncInterval);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(" required>)rawhtml");

#if AUDIO_SETTINGS_ENABLED == 1
  _server.sendContent(R"rawhtml(

      <h3>)rawhtml");
  _server.sendContent(Messages::audioHeader(lang));
  _server.sendContent(R"rawhtml(</h3>
      <label for="audio_file_prebuffer_size">)rawhtml");
  _server.sendContent(Messages::audioFilePrebufferSizeLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="number" id="audio_file_prebuffer_size" name="audio_file_prebuffer_size" min="0" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%u", audioFilePrebufferMs);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(">

      <label for="audio_host_prebuffer_size">)rawhtml");
  _server.sendContent(Messages::audioHostPrebufferSizeLabel(lang));
  _server.sendContent(R"rawhtml(</label>
      <input type="number" id="audio_host_prebuffer_size" name="audio_host_prebuffer_size" min="0" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%u", audioHostPrebufferMs);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(">)rawhtml");
#endif
  _server.sendContent(R"rawhtml(

      <button type="submit">)rawhtml");
  _server.sendContent(Messages::saveAndRestartBtn(lang));
  _server.sendContent(R"rawhtml(</button>
    </form>
    <a class="btn-secondary" href="/">)rawhtml");
  _server.sendContent(Messages::backToMenuBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    </div>
    <div id="savingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  _server.sendContent(Messages::savingMsgTitle(lang));
  _server.sendContent(R"rawhtml(</h2>
      <p>)rawhtml");
  _server.sendContent(Messages::savingMsgText(lang));
  _server.sendContent(R"rawhtml(</p>
    </div>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);

  _server.sendContent("");
}

void SettingsModule::handleSave() {
  _preferences.begin("sys", false);
  if (_server.hasArg("sys_name")) {
    _preferences.putBytes("name", _server.arg("sys_name").c_str(), _server.arg("sys_name").length() + 1);
  }
  if (_server.hasArg("sys_lang")) {
    uint8_t selectedLang = atoi(_server.arg("sys_lang").c_str());
    _preferences.putUChar("lang", selectedLang);
  }
  _preferences.end();

  _preferences.begin("wifi", false);
  _preferences.putBytes("ssid", _server.arg("wifi_ssid").c_str(), _server.arg("wifi_ssid").length() + 1);
  if (_server.arg("wifi_pw").length() > 0) {
    _preferences.putBytes("pw", _server.arg("wifi_pw").c_str(), _server.arg("wifi_pw").length() + 1);
  }
  _preferences.end();

  _preferences.begin("mqtt", false);
  _preferences.putBytes("broker", _server.arg("mqtt_broker").c_str(), _server.arg("mqtt_broker").length() + 1);
  
  int mqttPort = atoi(_server.arg("mqtt_port").c_str());
  _preferences.putInt("port", mqttPort > 0 ? mqttPort : 1883);
  
  _preferences.putBytes("baseTopic", _server.arg("mqtt_basetopic").c_str(), _server.arg("mqtt_basetopic").length() + 1);
  _preferences.putBytes("cBaseTopic", _server.arg("mqtt_commonbasetopic").c_str(), _server.arg("mqtt_commonbasetopic").length() + 1);
  _preferences.putBytes("clientId", _server.arg("mqtt_clientid").c_str(), _server.arg("mqtt_clientid").length() + 1);
  _preferences.putBytes("user", _server.arg("mqtt_user").c_str(), _server.arg("mqtt_user").length() + 1);
  if (_server.arg("mqtt_password").length() > 0) {
    _preferences.putBytes("pw", _server.arg("mqtt_password").c_str(), _server.arg("mqtt_password").length() + 1);
  }

  int mqttKeepAlive = atoi(_server.arg("mqtt_keepalive").c_str());
  _preferences.putInt("keepAliveSec", mqttKeepAlive > 0 ? mqttKeepAlive : 30);
  
  int mqttBufferSize = atoi(_server.arg("mqtt_buffersize").c_str());
  _preferences.putInt("bufferSize", mqttBufferSize > 0 ? mqttBufferSize : 512);
  
  _preferences.putBool("active", _server.hasArg("mqtt_active"));
  _preferences.putBool("ssl", _server.hasArg("mqtt_ssl"));
  _preferences.putBool("sslInsecure", _server.hasArg("mqtt_ssl_insecure"));
  _preferences.end();

  _preferences.begin("ntp", false);
  _preferences.putBytes("server1", _server.arg("ntp_server1").c_str(), _server.arg("ntp_server1").length() + 1);
  _preferences.putBytes("server2", _server.arg("ntp_server2").c_str(), _server.arg("ntp_server2").length() + 1);
  _preferences.putBytes("server3", _server.arg("ntp_server3").c_str(), _server.arg("ntp_server3").length() + 1);
  _preferences.putBytes("tz", _server.arg("ntp_timezone").c_str(), _server.arg("ntp_timezone").length() + 1);
  if (_server.hasArg("ntp_sync_interval")) {
    int syncInt = atoi(_server.arg("ntp_sync_interval").c_str());
    _preferences.putUInt("syncInt", syncInt > 0 ? (uint32_t)syncInt : 15);
  }
  _preferences.end();

#if AUDIO_SETTINGS_ENABLED == 1
  _preferences.begin("standardaudio", false);

  if (_server.hasArg("audio_file_prebuffer_size") && _server.arg("audio_file_prebuffer_size").length() > 0) {
    long val = atol(_server.arg("audio_file_prebuffer_size").c_str());
    if (val >= 0) {
      _preferences.putUInt("filePrebufferMs", (uint32_t)val);
    }
  } else if (_server.hasArg("audio_file_prebuffer_size")) {
    _preferences.remove("filePrebufferMs");
  }

  if (_server.hasArg("audio_host_prebuffer_size") && _server.arg("audio_host_prebuffer_size").length() > 0) {
    long val = atol(_server.arg("audio_host_prebuffer_size").c_str());
    if (val >= 0) {
      _preferences.putUInt("hostPrebufferMs", (uint32_t)val);
    }
  } else if (_server.hasArg("audio_host_prebuffer_size")) {
    _preferences.remove("hostPrebufferMs");
  }

  _preferences.end();
#endif

  if (LittleFS.begin(true)) {
    if (_server.hasArg("mqtt_cert") && _server.arg("mqtt_cert").length() > 0) {
      File certFile = LittleFS.open("/mqtt_ca.crt", "w");
      if (certFile) {
        certFile.print(_server.arg("mqtt_cert").c_str());
        certFile.close();
      }
    } else if (LittleFS.exists("/mqtt_ca.crt")) {
      LittleFS.remove("/mqtt_ca.crt");
    }
  }

  _server.sendHeader("Location", "/saved");
  _server.send(303);

  delay(1000);
  ESP.restart();
}

void SettingsModule::handleSaved() {
  Language lang = getLanguage();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>)rawhtml");
  _server.sendContent(Messages::settingsSavedTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
    <p>)rawhtml");
  _server.sendContent(Messages::deviceRestartedText(lang));
  _server.sendContent(R"rawhtml(</p>
    <a class="btn" href="/settings">)rawhtml");
  _server.sendContent(Messages::refreshBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    <a class="btn-secondary" href="/">)rawhtml");
  _server.sendContent(Messages::backToMenuBtn(lang));
  _server.sendContent(R"rawhtml(</a>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleFactoryResetConfirm() {
  Language lang = getLanguage();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>)rawhtml");
  _server.sendContent(Messages::factoryResetConfirmTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
    <p>)rawhtml");
  _server.sendContent(Messages::factoryResetConfirmText(lang));
  _server.sendContent(R"rawhtml(</p>
    <form id="factoryResetForm" action="/factory-reset" method="POST">
      <button type="button" class="btn-danger" onclick="if(confirm(')rawhtml");
  _server.sendContent(Messages::factoryResetConfirmQuestion(lang));
  _server.sendContent(R"rawhtml(')){document.getElementById('factoryResetForm').submit();}">)rawhtml");
  _server.sendContent(Messages::factoryResetBtn(lang));
  _server.sendContent(R"rawhtml(</button>
    </form>
    <a class="btn-secondary" href="/">)rawhtml");
  _server.sendContent(Messages::backToMenuBtn(lang));
  _server.sendContent(R"rawhtml(</a>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleFactoryReset() {
  Language lang = getLanguage();
  _factoryResetModule.factoryReset();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>)rawhtml");
  _server.sendContent(Messages::factoryResetCompleteTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
    <p>)rawhtml");
  _server.sendContent(Messages::factoryResetCompleteText(lang));
  _server.sendContent(R"rawhtml(</p>
    <p>)rawhtml");
  _server.sendContent(Messages::factoryResetApNotice(lang));
  _server.sendContent(R"rawhtml(</p>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");

  delay(1000);
  ESP.restart();
}

void SettingsModule::handleRestart() {
  _server.sendHeader("Location", "/restarted");
  _server.send(303);

  delay(1000);
  ESP.restart();
}

void SettingsModule::handleRestarted() {
  Language lang = getLanguage();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>)rawhtml");
  _server.sendContent(Messages::deviceRestartedTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
    <a class="btn-secondary" href="/">)rawhtml");
  _server.sendContent(Messages::backToMenuBtn(lang));
  _server.sendContent(R"rawhtml(</a>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleUpdateForm() {
  Language lang = getLanguage();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);

  _server.sendContent(R"rawhtml(
    <div id="updateContent">
      <h2>)rawhtml");
  _server.sendContent(Messages::otaPageTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
      <form id="uploadForm" method="POST" action="/update" enctype="multipart/form-data">
        <label>)rawhtml");
  _server.sendContent(Messages::otaSelectFileLabel(lang));
  _server.sendContent(R"rawhtml(</label>
        <input type="file" name="update" accept=".bin" required style="margin-bottom: 16px;">
        <button type="submit" class="btn" onclick="if(this.form.checkValidity()){document.getElementById('updateContent').style.display='none';document.getElementById('uploadingMsg').style.display='block';}">)rawhtml");
  _server.sendContent(Messages::otaUploadBtn(lang));
  _server.sendContent(R"rawhtml(</button>
      </form>
      <a class="btn-secondary" href="/" style="margin-top: 12px;">)rawhtml");
  _server.sendContent(Messages::backToMenuBtn(lang));
  _server.sendContent(R"rawhtml(</a>
    </div>
    <div id="uploadingMsg" style="display:none;text-align:center;">
      <h2>)rawhtml");
  _server.sendContent(Messages::otaUpdatingTitle(lang));
  _server.sendContent(R"rawhtml(</h2>)rawhtml");
  sendDeviceName();
  _server.sendContent(R"rawhtml(
      <p>)rawhtml");
  _server.sendContent(Messages::otaUpdatingText(lang));
  _server.sendContent(R"rawhtml(</p>
    </div>
)rawhtml");

  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleUpdateUpload() {
  HTTPUpload& upload = _server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    Serial.printf("OTA Update Start: %s\n", upload.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (Update.end(true)) {
      Serial.printf("OTA Update Success: %u B\n", upload.totalSize);
    } else {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.end();
    Serial.println("OTA Update Aborted");
  }
}

void SettingsModule::handleUpdateResponse() {
  Language lang = getLanguage();
  bool success = !Update.hasError();

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html; charset=utf-8", "");
  _server.sendContent(PAGE_HEAD);

  if (success) {
    _server.sendContent(R"rawhtml(
      <h2>)rawhtml");
    _server.sendContent(Messages::otaSuccessTitle(lang));
    _server.sendContent(R"rawhtml(</h2>)rawhtml");
    sendDeviceName();
    _server.sendContent(R"rawhtml(
      <p>)rawhtml");
    _server.sendContent(Messages::otaSuccessText(lang));
    _server.sendContent(R"rawhtml(</p>
      <script>setTimeout(function(){ window.location.href = '/'; }, 8000);</script>
)rawhtml");
  } else {
    _server.sendContent(R"rawhtml(
      <h2 style="color:#e74c3c;">)rawhtml");
    _server.sendContent(Messages::otaFailedTitle(lang));
    _server.sendContent(R"rawhtml(</h2>)rawhtml");
    sendDeviceName();
    _server.sendContent(R"rawhtml(
      <p>)rawhtml");
    _server.sendContent(Messages::otaFailedText(lang));
    _server.sendContent(R"rawhtml(</p>
      <a class="btn" href="/update">)rawhtml");
    _server.sendContent(Messages::otaTryAgainBtn(lang));
    _server.sendContent(R"rawhtml(</a>
)rawhtml");
  }

  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");

  if (success) {
    delay(1000);
    ESP.restart();
  }
}

void SettingsModule::handleFavicon() {
  _server.send(204);
}

void SettingsModule::handleNotFound() {
  Serial.printf("[HTTP %lums] NOT_FOUND uri=%s\n", millis(), _server.uri().c_str());
  handleMenu();
}

void SettingsModule::sendValue(const char* value) {
  if (value != nullptr && value[0] != '\0') {
    _server.sendContent(value);
  }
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
