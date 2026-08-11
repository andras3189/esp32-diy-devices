#include "SettingsModule.h"
#include <SPIFFS.h>

SettingsModule::SettingsModule() : _server(80) {}

void SettingsModule::setup() {
  _server.on("/", [this]() { handleRoot(); });
  _server.on("/config", [this]() { handleRoot(); });
  _server.on("/save", HTTP_POST, [this]() { handleSave(); });
  _server.onNotFound([this]() { handleNotFound(); });

  _server.begin();
  Serial.println("Settings WebServer started on port 80");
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
  _preferences.end();

  String mqttCert = "";
  if (SPIFFS.begin(true) && SPIFFS.exists("/mqtt_ca.crt")) {
    File certFile = SPIFFS.open("/mqtt_ca.crt", "r");
    if (certFile) {
      mqttCert = certFile.readString();
      certFile.close();
    }
  }

  String html = R"rawhtml(
<!DOCTYPE html>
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
button { width: 100%; padding: 12px; margin-top: 24px; background-color: #4caf50; color: white; border: none; border-radius: 6px; font-size: 16px; font-weight: bold; cursor: pointer; }
button:hover { background-color: #45a049; }
</style>
</head>
<body>
<div class="card">
<h2>Device Setup</h2>
<form action="/save" method="POST">
<h3>Wi-Fi Settings</h3>
<label for="wifi_ssid">SSID</label>
<input type="text" id="wifi_ssid" name="wifi_ssid" value=")rawhtml";

  html += wifiSsid;
  html += R"rawhtml(" required>

<label for="wifi_pw">Password</label>
<input type="password" id="wifi_pw" name="wifi_pw" value=")rawhtml";

  html += wifiPw;
  html += R"rawhtml(">

<h3>MQTT Settings</h3>
<label style="display:flex;align-items:center;gap:8px;">
<input type="checkbox" name="mqtt_active" value="1")rawhtml";

  html += active ? " checked" : "";
  html += R"rawhtml(> MQTT Active
</label>

<label for="mqtt_broker">Broker</label>
<input type="text" id="mqtt_broker" name="mqtt_broker" value=")rawhtml";

  html += mqttBroker;
  html += R"rawhtml(">

<label for="mqtt_port">Port</label>
<input type="number" id="mqtt_port" name="mqtt_port" value=")rawhtml";

  html += String(mqttPort);
  html += R"rawhtml(">

<label style="display:flex;align-items:center;gap:8px;">
<input type="checkbox" name="mqtt_ssl" value="1")rawhtml";

  html += mqttSsl ? " checked" : "";
  html += R"rawhtml(> Use SSL
</label>

<label for="mqtt_basetopic">Base Topic</label>
<input type="text" id="mqtt_basetopic" name="mqtt_basetopic" value=")rawhtml";

  html += mqttBaseTopic;
  html += R"rawhtml(">

<label for="mqtt_commonbasetopic">Common Base Topic</label>
<input type="text" id="mqtt_commonbasetopic" name="mqtt_commonbasetopic" value=")rawhtml";

  html += mqttCommonBaseTopic;
  html += R"rawhtml(">

<label for="mqtt_clientid">Client ID</label>
<input type="text" id="mqtt_clientid" name="mqtt_clientid" value=")rawhtml";

  html += mqttClientId;
  html += R"rawhtml(">

<label for="mqtt_user">Username</label>
<input type="text" id="mqtt_user" name="mqtt_user" value=")rawhtml";

  html += mqttUser;
  html += R"rawhtml(">

<label for="mqtt_password">Password</label>
<input type="password" id="mqtt_password" name="mqtt_password" value=")rawhtml";

  html += mqttPassword;
  html += R"rawhtml(">

<label for="mqtt_keepalive">Keep Alive (seconds)</label>
<input type="number" id="mqtt_keepalive" name="mqtt_keepalive" value=")rawhtml";

  html += String(mqttKeepAliveSeconds);
  html += R"rawhtml(">

<label for="mqtt_buffersize">Buffer Size (bytes)</label>
<input type="number" id="mqtt_buffersize" name="mqtt_buffersize" value=")rawhtml";

  html += String(mqttBufferSize);
  html += R"rawhtml(">

<label for="mqtt_cert">CA Certificate (PEM)</label>
<textarea id="mqtt_cert" name="mqtt_cert" rows="6" placeholder="-----BEGIN CERTIFICATE-----&#10;...&#10;-----END CERTIFICATE-----" style="width:100%;padding:10px;border-radius:6px;border:1px solid #333;background-color:#2c2c2c;color:#fff;box-sizing:border-box;font-family:monospace;font-size:12px;">)rawhtml";

  html += mqttCert;
  html += R"rawhtml(</textarea>

<button type="submit">Save &amp; Restart</button>
</form>
</div>
</body>
</html>
)rawhtml";

  _server.send(200, "text/html", html);
}

void SettingsModule::handleSave() {
  String wifiSsid = _server.arg("wifi_ssid");
  String wifiPw = _server.arg("wifi_pw");

  String mqttBroker = _server.arg("mqtt_broker");
  int mqttPort = _server.arg("mqtt_port").toInt();
  if (mqttPort <= 0)
    mqttPort = 1883;
  String mqttBaseTopic = _server.arg("mqtt_basetopic");
  String mqttCommonBaseTopic = _server.arg("mqtt_commonbasetopic");
  String mqttClientId = _server.arg("mqtt_clientid");
  String mqttUser = _server.arg("mqtt_user");
  String mqttPassword = _server.arg("mqtt_password");
  int mqttKeepAlive = _server.arg("mqtt_keepalive").toInt();
  if (mqttKeepAlive <= 0)
    mqttKeepAlive = 30;
  int mqttBufferSize = _server.arg("mqtt_buffersize").toInt();
  if (mqttBufferSize <= 0)
    mqttBufferSize = 512;
  bool mqttActive = _server.hasArg("mqtt_active");
  bool mqttSsl = _server.hasArg("mqtt_ssl");
  String mqttCert = _server.arg("mqtt_cert");

  // Save Wi-Fi preferences using putBytes
  _preferences.begin("wifi", false);
  _preferences.putBytes("ssid", wifiSsid.c_str(), wifiSsid.length() + 1);
  _preferences.putBytes("pw", wifiPw.c_str(), wifiPw.length() + 1);
  _preferences.end();

  // Save MQTT preferences using putBytes
  _preferences.begin("mqtt", false);
  _preferences.putBytes("broker", mqttBroker.c_str(), mqttBroker.length() + 1);
  _preferences.putInt("port", mqttPort);
  _preferences.putBytes("baseTopic", mqttBaseTopic.c_str(), mqttBaseTopic.length() + 1);
  _preferences.putBytes("cBaseTopic", mqttCommonBaseTopic.c_str(), mqttCommonBaseTopic.length() + 1);
  _preferences.putBytes("clientId", mqttClientId.c_str(), mqttClientId.length() + 1);
  _preferences.putBytes("user", mqttUser.c_str(), mqttUser.length() + 1);
  _preferences.putBytes("pw", mqttPassword.c_str(), mqttPassword.length() + 1);
  _preferences.putInt("keepAliveSec", mqttKeepAlive);
  _preferences.putInt("bufferSize", mqttBufferSize);
  _preferences.putBool("active", mqttActive);
  _preferences.putBool("ssl", mqttSsl);
  _preferences.end();

  mqttCert.trim();
  if (SPIFFS.begin(true)) {
    if (mqttCert.length() > 0) {
      File certFile = SPIFFS.open("/mqtt_ca.crt", "w");
      if (certFile) {
        certFile.print(mqttCert);
        certFile.close();
      }
    } else if (SPIFFS.exists("/mqtt_ca.crt")) {
      SPIFFS.remove("/mqtt_ca.crt");
    }
  }

  _server.send(200, "text/html", "<html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head><body style='background-color:#121212;color:#fff;font-family:sans-serif;text-align:center;padding-top:50px;'><h2>Settings Saved!</h2><p>Rebooting device...</p></body></html>");
  delay(1000);
  ESP.restart();
}

void SettingsModule::handleNotFound() {
  handleRoot();
}