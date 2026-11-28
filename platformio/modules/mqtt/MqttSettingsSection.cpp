#include "MqttSettingsSection.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <stdlib.h>
#include <string.h>

#include "preferences/PreferencesUpdater.h"

void MqttSettingsSection::renderHtml(httpd_req_t* req, Language lang) {
  char mqttBroker[65] = "";
  char mqttBaseTopic[65] = "";
  char mqttCommonBaseTopic[65] = "";
  char mqttClientId[65] = "";
  char mqttUser[65] = "";
  char mqttPassword[65] = "";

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

  sendChunk(req, R"rawhtml(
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
  sendChunk(req, R"rawhtml(</textarea>)rawhtml");
}

void MqttSettingsSection::save(const HttpFormParser& form) {
  _preferences.begin("mqtt", false);
  const char* mqttBroker = form.getArg("mqtt_broker");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "broker", mqttBroker);

  int mqttPort = atoi(form.getArg("mqtt_port"));
  PreferencesUpdater::putIntIfChanged(_preferences, "port", mqttPort > 0 ? mqttPort : 1883);

  const char* mqttBaseTopic = form.getArg("mqtt_basetopic");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "baseTopic", mqttBaseTopic);
  const char* mqttCommonBaseTopic = form.getArg("mqtt_commonbasetopic");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "cBaseTopic", mqttCommonBaseTopic);
  const char* mqttClientId = form.getArg("mqtt_clientid");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "clientId", mqttClientId);
  const char* mqttUser = form.getArg("mqtt_user");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "user", mqttUser);
  const char* mqttPw = form.getArg("mqtt_password");
  if (mqttPw[0] != '\0') {
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "pw", mqttPw);
  }

  int mqttKeepAlive = atoi(form.getArg("mqtt_keepalive"));
  PreferencesUpdater::putIntIfChanged(_preferences, "keepAliveSec", mqttKeepAlive > 0 ? mqttKeepAlive : 30);

  int mqttBufferSize = atoi(form.getArg("mqtt_buffersize"));
  PreferencesUpdater::putIntIfChanged(_preferences, "bufferSize", mqttBufferSize > 0 ? mqttBufferSize : 512);

  PreferencesUpdater::putBoolIfChanged(_preferences, "active", form.hasArg("mqtt_active"));
  PreferencesUpdater::putBoolIfChanged(_preferences, "ssl", form.hasArg("mqtt_ssl"));
  PreferencesUpdater::putBoolIfChanged(_preferences, "sslInsecure", form.hasArg("mqtt_ssl_insecure"));
  _preferences.end();

  if (LittleFS.begin(true)) {
    const char* cert = form.getArg("mqtt_cert");
    if (form.hasArg("mqtt_cert") && cert[0] != '\0') {
      size_t certLen = strlen(cert);
      bool changed = true;
      if (LittleFS.exists("/mqtt_ca.crt")) {
        File existingFile = LittleFS.open("/mqtt_ca.crt", "r");
        if (existingFile) {
          if (existingFile.size() == certLen && certLen < sizeof(_mqttCaCert)) {
            size_t read = existingFile.readBytes(_mqttCaCert, certLen);
            if (read == certLen && memcmp(_mqttCaCert, cert, certLen) == 0) {
              changed = false;
            }
          }
          existingFile.close();
        }
      }
      if (changed) {
        File certFile = LittleFS.open("/mqtt_ca.crt", "w");
        if (certFile) {
          certFile.print(cert);
          certFile.close();
        }
      }
    } else if (LittleFS.exists("/mqtt_ca.crt")) {
      LittleFS.remove("/mqtt_ca.crt");
    }
  }
}
