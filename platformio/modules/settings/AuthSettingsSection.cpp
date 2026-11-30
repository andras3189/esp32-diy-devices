#include "AuthSettingsSection.h"

#include <string.h>

#include "http/HtmlChunkWriter.h"
#include "preferences/PreferencesUpdater.h"

void AuthSettingsSection::renderHtml(httpd_req_t* req, Language lang) {
  char authUser[65] = "";
  char authPw[65] = "";

  _preferences.begin(NVS_NAMESPACE, true);
  bool active = _preferences.getBool("active", false);
  _preferences.getBytes("user", authUser, sizeof(authUser) - 1);
  _preferences.getBytes("pw", authPw, sizeof(authPw) - 1);
  _preferences.end();

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <h3>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::authHeader(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h3>
      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="auth_active" value="1")rawhtml");

  if (active) {
    HtmlChunkWriter::sendChunk(req, " checked");
  }
  HtmlChunkWriter::sendChunk(req, R"rawhtml(> )rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::authActiveLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      </label>

      <label for="auth_user">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::authUserLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="auth_user" name="auth_user" value=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, authUser);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">

      <label for="auth_pw">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::authPasswordLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="password" id="auth_pw" name="auth_pw" value="" placeholder=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, strlen(authPw) > 0 ? "********" : "");
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">)rawhtml");
}

void AuthSettingsSection::save(const HttpFormParser& form) {
  _preferences.begin(NVS_NAMESPACE, false);
  PreferencesUpdater::putBoolIfChanged(_preferences, "active", form.hasArg("auth_active"));
  const char* authUser = form.getArg("auth_user");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "user", authUser);
  const char* authPw = form.getArg("auth_pw");
  if (authPw[0] != '\0') {
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "pw", authPw);
  }
  _preferences.end();
}
