#include "WifiSettingsSection.h"

#include <string.h>

#include "http/HtmlChunkWriter.h"
#include "preferences/PreferencesUpdater.h"

void WifiSettingsSection::renderHtml(httpd_req_t* req, Language lang) {
  char wifiSsid[33] = "";
  char wifiPw[65] = "";

  _preferences.begin("wifi", true);
  _preferences.getBytes("ssid", wifiSsid, sizeof(wifiSsid) - 1);
  _preferences.getBytes("pw", wifiPw, sizeof(wifiPw) - 1);
  bool wifiSleep = _preferences.getBool("sleep", WIFI_SLEEP_DEFAULT);
  _preferences.end();

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <h3>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::wifiHeader(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h3>
      <label for="wifi_ssid">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::wifiSsidLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="wifi_ssid" name="wifi_ssid" value=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, wifiSsid);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(" required>

      <label for="wifi_pw">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::wifiPwLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="password" id="wifi_pw" name="wifi_pw" value="" placeholder=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, strlen(wifiPw) > 0 ? "********" : "");
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">

      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="wifi_sleep" value="1")rawhtml");

  if (wifiSleep) {
    HtmlChunkWriter::sendChunk(req, " checked");
  }
  HtmlChunkWriter::sendChunk(req, R"rawhtml(> )rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::wifiSleepLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      </label>)rawhtml");
}

void WifiSettingsSection::save(const HttpFormParser& form) {
  _preferences.begin("wifi", false);
  const char* wifiSsid = form.getArg("wifi_ssid");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "ssid", wifiSsid);
  const char* wifiPw = form.getArg("wifi_pw");
  if (wifiPw[0] != '\0') {
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "pw", wifiPw);
  }
  PreferencesUpdater::putBoolIfChanged(_preferences, "sleep", form.hasArg("wifi_sleep"));
  _preferences.end();
}
