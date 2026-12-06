#include "HighPrecisionTimeSettingsSection.h"

#include <string.h>

#include "http/HtmlChunkWriter.h"
#include "preferences/PreferencesUpdater.h"

void HighPrecisionTimeSettingsSection::renderHtml(httpd_req_t* req, Language lang) {
  char server[65] = "";

  _preferences.begin("ntp", true);
  bool enabled = _preferences.getBool("hpEnabled", false);
  _preferences.getBytes("hpServer", server, sizeof(server) - 1);
  _preferences.end();

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <h3>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::hpSyncHeader(lang));
  // The server is required only while the sync is enabled
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h3>
      <label style="display:flex;align-items:center;gap:8px;">
        <input type="checkbox" name="hp_enabled" value="1"
               onchange="document.getElementById('hp_server').required=this.checked")rawhtml");
  if (enabled) {
    HtmlChunkWriter::sendChunk(req, " checked");
  }
  HtmlChunkWriter::sendChunk(req, R"rawhtml(> )rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::hpSyncActiveLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      </label>

      <label for="hp_server">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::hpSyncServerLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="hp_server" name="hp_server" value=")rawhtml");
  HtmlChunkWriter::sendEscaped(req, server);
  HtmlChunkWriter::sendChunk(req, "\"");
  if (enabled) {
    HtmlChunkWriter::sendChunk(req, " required");
  }
  HtmlChunkWriter::sendChunk(req, ">");
}

void HighPrecisionTimeSettingsSection::save(const HttpFormParser& form) {
  const char* server = form.getArg("hp_server");
  // Also enforced here: enabled without a server would never sync
  bool enabled = form.hasArg("hp_enabled") && server[0] != '\0';

  _preferences.begin("ntp", false);
  PreferencesUpdater::putBoolIfChanged(_preferences, "hpEnabled", enabled);
  if (server[0] != '\0') {
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "hpServer", server);
  } else {
    PreferencesUpdater::removeIfExists(_preferences, "hpServer");
  }
  _preferences.end();
}
