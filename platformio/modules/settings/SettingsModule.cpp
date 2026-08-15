#include "SettingsModule.h"
#include <SPIFFS.h>
#include <nvs_flash.h>

static const char* PAGE_HEAD = R"rawhtml(<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Device Settings</title>
  <style>
    body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; background-color: #121212; color: #e0e0e0; margin: 0; padding: 20px; }
    .card { background-color: #1e1e1e; max-width: 450px; margin: 0 auto; padding: 24px; border-radius: 12px; box-shadow: 0 4px 16px rgba(0,0,0,0.5); }
    h2 { color: #4caf50; margin-top: 0; text-align: center; }
    h3 { color: #90caf9; border-bottom: 1px solid #333; padding-bottom: 6px; margin-top: 20px; }
    label { display: block; margin: 10px 0 4px 0; font-size: 14px; color: #b0bec5; }
    input[type=text], input[type=password], input[type=number] { width: 100%; padding: 10px; border-radius: 6px; border: 1px solid #333; background-color: #2c2c2c; color: #fff; box-sizing: border-box; font-size: 14px; }
    input:focus { outline: none; border-color: #4caf50; }
    button, a.btn, a.btn-secondary, a.btn-danger { display: block; width: 100%; padding: 12px; margin-top: 16px; border: none; border-radius: 6px; font-size: 16px; font-weight: bold; cursor: pointer; text-align: center; text-decoration: none; box-sizing: border-box; color: #fff; }
    button, a.btn { background-color: #4caf50; }
    button:hover, a.btn:hover { background-color: #45a049; }
    button.btn-secondary, a.btn-secondary { background-color: #555; }
    button.btn-secondary:hover, a.btn-secondary:hover { background-color: #666; }
    button.btn-danger, a.btn-danger { background-color: #c0392b; }
    button.btn-danger:hover, a.btn-danger:hover { background-color: #a93226; }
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

SettingsModule::SettingsModule() : _server(80) {}

void SettingsModule::setup() {
  _server.on("/", [this]() { handleMenu(); });
  _server.on("/settings", [this]() { handleRoot(); });
  _server.on("/config", [this]() { handleRoot(); });
  _server.on("/save", HTTP_POST, [this]() { handleSave(); });
  _server.on("/saved", [this]() { handleSaved(); });
  _server.on("/factory-reset", HTTP_GET, [this]() { handleFactoryResetConfirm(); });
  _server.on("/factory-reset", HTTP_POST, [this]() { handleFactoryReset(); });
  _server.on("/restart", HTTP_POST, [this]() { handleRestart(); });
  _server.on("/restarted", [this]() { handleRestarted(); });
  _server.onNotFound([this]() { handleMenu(); });

  _server.begin();
  Serial.println("Settings WebServer started on port 80");
}

void SettingsModule::handleMenu() {
  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <div id="menuContent">
    <h2>Device Menu</h2>
    <a class="btn" href="/settings">Settings</a>
    <a class="btn-secondary" href="/factory-reset">Factory Reset</a>
    <form id="restartForm" action="/restart" method="POST">
      <button type="button" class="btn-secondary" onclick="if(confirm('Restart the device now?')){document.getElementById('menuContent').style.display='none';document.getElementById('restartingMsg').style.display='block';document.getElementById('restartForm').submit();}">Restart Device</button>
    </form>
    </div>
    <div id="restartingMsg" style="display:none;text-align:center;">
      <h2>Restarting device...</h2>
      <p>Please wait...</p>
    </div>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::loop() {
  _server.handleClient();
}

void SettingsModule::handleRoot() {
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

  memset(_mqttCaCert, 0, sizeof(_mqttCaCert));
  if (SPIFFS.begin(true) && SPIFFS.exists("/mqtt_ca.crt")) {
    File certFile = SPIFFS.open("/mqtt_ca.crt", "r");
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

  // HTTP Chunked response a memóriatakarékosságért
  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");

  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <div id="settingsForm">
    <h2>Device Setup</h2>
    <form action="/save" method="POST" onsubmit="document.getElementById('settingsForm').style.display='none';document.getElementById('savingMsg').style.display='block';">
      <h3>Wi-Fi Settings</h3>
      <label for="wifi_ssid">SSID</label>
      <input type="text" id="wifi_ssid" name="wifi_ssid" value=")rawhtml");

  sendValue(wifiSsid);
  _server.sendContent(R"rawhtml(" required>

      <label for="wifi_pw">Password</label>
      <input type="password" id="wifi_pw" name="wifi_pw" value="" placeholder=")rawhtml");

  sendValue(strlen(wifiPw) > 0 ? "********" : "");
  _server.sendContent(R"rawhtml(">

      <h3>MQTT Settings</h3>
      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_active" value="1")rawhtml");

  if (active) _server.sendContent(" checked");
  _server.sendContent(R"rawhtml(> MQTT Active
      </label>

      <label for="mqtt_broker">Broker</label>
      <input type="text" id="mqtt_broker" name="mqtt_broker" value=")rawhtml");

  sendValue(mqttBroker);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_port">Port</label>
      <input type="number" id="mqtt_port" name="mqtt_port" value=")rawhtml");

  char numBuf[16];
  snprintf(numBuf, sizeof(numBuf), "%d", mqttPort);
  _server.sendContent(numBuf);

  _server.sendContent(R"rawhtml(">

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_ssl" value="1")rawhtml");

  if (mqttSsl) _server.sendContent(" checked");
  _server.sendContent(R"rawhtml(> Use SSL
      </label>

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="mqtt_ssl_insecure" value="1")rawhtml");

  if (mqttSslInsecure) _server.sendContent(" checked");
  _server.sendContent(R"rawhtml(> Insecure SSL
      </label>

      <label for="mqtt_basetopic">Base Topic</label>
      <input type="text" id="mqtt_basetopic" name="mqtt_basetopic" value=")rawhtml");

  sendValue(mqttBaseTopic);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_commonbasetopic">Common Base Topic</label>
      <input type="text" id="mqtt_commonbasetopic" name="mqtt_commonbasetopic" value=")rawhtml");

  sendValue(mqttCommonBaseTopic);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_clientid">Client ID</label>
      <input type="text" id="mqtt_clientid" name="mqtt_clientid" value=")rawhtml");

  sendValue(mqttClientId);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_user">Username</label>
      <input type="text" id="mqtt_user" name="mqtt_user" value=")rawhtml");

  sendValue(mqttUser);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_password">Password</label>
      <input type="password" id="mqtt_password" name="mqtt_password" value="" placeholder=")rawhtml");

  sendValue(strlen(mqttPassword) > 0 ? "********" : "");
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_keepalive">Keep Alive (seconds)</label>
      <input type="number" id="mqtt_keepalive" name="mqtt_keepalive" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%d", mqttKeepAliveSeconds);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_buffersize">Buffer Size (bytes)</label>
      <input type="number" id="mqtt_buffersize" name="mqtt_buffersize" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%d", mqttBufferSize);
  _server.sendContent(numBuf);
  _server.sendContent(R"rawhtml(">

      <label for="mqtt_cert">CA Certificate (PEM)</label>
      <textarea id="mqtt_cert" name="mqtt_cert" rows="6" placeholder="-----BEGIN CERTIFICATE-----&#10;...&#10;-----END CERTIFICATE-----" style="width:100%;padding:10px;border-radius:6px;border:1px solid #333;background-color:#2c2c2c;color:#fff;box-sizing:border-box;font-family:monospace;font-size:12px;">)rawhtml");

  sendValue(_mqttCaCert);
  _server.sendContent(R"rawhtml(</textarea>

      <h3>NTP Settings</h3>
      <label for="ntp_server1">NTP Server 1</label>
      <input type="text" id="ntp_server1" name="ntp_server1" value=")rawhtml");

  sendValue(ntpServer1);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_server2">NTP Server 2</label>
      <input type="text" id="ntp_server2" name="ntp_server2" value=")rawhtml");

  sendValue(ntpServer2);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_server3">NTP Server 3</label>
      <input type="text" id="ntp_server3" name="ntp_server3" value=")rawhtml");

  sendValue(ntpServer3);
  _server.sendContent(R"rawhtml(" required>

      <label for="ntp_timezone">Timezone (POSIX TZ format)</label>
      <input type="text" id="ntp_timezone" name="ntp_timezone" value=")rawhtml");

  sendValue(ntpTimeZone);
  _server.sendContent(R"rawhtml(" required>

      <button type="submit">Save &amp; Restart</button>
    </form>
    <a class="btn-secondary" href="/">Back to Menu</a>
    </div>
    <div id="savingMsg" style="display:none;text-align:center;">
      <h2>Saving settings...</h2>
      <p>Device is restarting...</p>
    </div>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);

  _server.sendContent(""); // Lezárja a chunked streamet
}

void SettingsModule::handleSave() {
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
  _preferences.end();

  if (SPIFFS.begin(true)) {
    if (_server.hasArg("mqtt_cert") && _server.arg("mqtt_cert").length() > 0) {
      File certFile = SPIFFS.open("/mqtt_ca.crt", "w");
      if (certFile) {
        certFile.print(_server.arg("mqtt_cert").c_str());
        certFile.close();
      }
    } else if (SPIFFS.exists("/mqtt_ca.crt")) {
      SPIFFS.remove("/mqtt_ca.crt");
    }
  }

  _server.sendHeader("Location", "/saved");
  _server.send(303);

  delay(1000);
  ESP.restart();
}

void SettingsModule::handleSaved() {
  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>Settings Saved!</h2>
    <p>Device restarted.</p>
    <a class="btn" href="/settings">Refresh</a>
    <a class="btn-secondary" href="/">Back to Menu</a>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleFactoryResetConfirm() {
  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>Factory Reset</h2>
    <p>This will erase all saved settings (Wi-Fi, MQTT, NTP, and other device preferences) and restart the device in AP setup mode. This cannot be undone.</p>
    <form id="factoryResetForm" action="/factory-reset" method="POST">
      <button type="button" class="btn-danger" onclick="if(confirm('This will erase ALL settings and cannot be undone. Continue?')){document.getElementById('factoryResetForm').submit();}">Factory Reset</button>
    </form>
    <a class="btn-secondary" href="/">Back to Menu</a>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleFactoryReset() {
  nvs_flash_erase();
  nvs_flash_init();

  if (SPIFFS.begin(true) && SPIFFS.exists("/mqtt_ca.crt")) {
    SPIFFS.remove("/mqtt_ca.crt");
  }

  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>Factory Reset Complete</h2>
    <p>All settings have been erased.</p>
    <p>The device is restarting in AP setup mode.<br>Connect to the Wi-Fi network starting with <b>ESP32_AP_</b> to set it up again.</p>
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
  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");
  _server.sendContent(PAGE_HEAD);
  _server.sendContent(R"rawhtml(
    <h2>Device Restarted</h2>
    <a class="btn-secondary" href="/">Back to Menu</a>
)rawhtml");
  _server.sendContent(PAGE_FOOTER);
  _server.sendContent("");
}

void SettingsModule::handleNotFound() {
  handleMenu();
}

void SettingsModule::sendValue(const char* value) {
  if (value != nullptr && value[0] != '\0') {
    _server.sendContent(value);
  }
}
