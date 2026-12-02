#include "NtpSettingsSection.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "http/HtmlChunkWriter.h"
#include "preferences/PreferencesUpdater.h"

void NtpSettingsSection::renderHtml(httpd_req_t* req, Language lang) {
  char ntpServer1[65] = "pool.ntp.org";
  char ntpServer2[65] = "";
  char ntpServer3[65] = "";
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
  uint8_t ntpSyncModeVal = _preferences.getUChar("syncMode", static_cast<uint8_t>(NTP_SYNC_MODE_DEFAULT));
  _preferences.end();

  NtpSyncMode ntpSyncMode = (ntpSyncModeVal == static_cast<uint8_t>(NtpSyncMode::HIGH_PRECISION))
                                ? NtpSyncMode::HIGH_PRECISION
                                : NtpSyncMode::BUILTIN;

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

  HtmlChunkWriter::sendChunk(req, R"rawhtml(
      <h3>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpHeader(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h3>
      <label for="ntp_sync_mode">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpSyncModeLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <select id="ntp_sync_mode" name="ntp_sync_mode">
        <option value="0")rawhtml");
  if (ntpSyncMode == NtpSyncMode::BUILTIN) {
    HtmlChunkWriter::sendChunk(req, " selected");
  }
  HtmlChunkWriter::sendChunk(req, ">");
  HtmlChunkWriter::sendChunk(req, Messages::ntpSyncModeBuiltin(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</option>
        <option value="1")rawhtml");
  if (ntpSyncMode == NtpSyncMode::HIGH_PRECISION) {
    HtmlChunkWriter::sendChunk(req, " selected");
  }
  HtmlChunkWriter::sendChunk(req, ">");
  HtmlChunkWriter::sendChunk(req, Messages::ntpSyncModeHighPrecision(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</option>
      </select>

      <label for="ntp_server1">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpServer1Label(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_server1" name="ntp_server1" value=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, ntpServer1);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(" required>

      <label for="ntp_server2">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpServer2Label(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_server2" name="ntp_server2" value=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, ntpServer2);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">

      <label for="ntp_server3">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpServer3Label(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_server3" name="ntp_server3" value=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, ntpServer3);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">

      <label for="ntp_timezone">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpTimezoneLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="text" id="ntp_timezone" name="ntp_timezone" value=")rawhtml");

  HtmlChunkWriter::sendEscaped(req, ntpTimeZone);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(" required>

      <label for="ntp_sync_interval">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::ntpSyncIntervalLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="number" id="ntp_sync_interval" name="ntp_sync_interval" min="1" value=")rawhtml");

  char numBuf[16];
  snprintf(numBuf, sizeof(numBuf), "%u", ntpSyncInterval);
  HtmlChunkWriter::sendChunk(req, numBuf);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(" required>)rawhtml");
}

void NtpSettingsSection::save(const HttpFormParser& form) {
  _preferences.begin("ntp", false);
  if (form.hasArg("ntp_sync_mode")) {
    int modeInt = atoi(form.getArg("ntp_sync_mode"));
    uint8_t modeVal = (modeInt == static_cast<int>(NtpSyncMode::HIGH_PRECISION))
                          ? static_cast<uint8_t>(NtpSyncMode::HIGH_PRECISION)
                          : static_cast<uint8_t>(NtpSyncMode::BUILTIN);
    PreferencesUpdater::putUCharIfChanged(_preferences, "syncMode", modeVal);
  }
  const char* ntp1 = form.getArg("ntp_server1");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "server1", ntp1);
  const char* ntp2 = form.getArg("ntp_server2");
  if (ntp2[0] != '\0') {
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "server2", ntp2);
  } else {
    PreferencesUpdater::removeIfExists(_preferences, "server2");
  }
  const char* ntp3 = form.getArg("ntp_server3");
  if (ntp3[0] != '\0') {
    PreferencesUpdater::putStringBytesIfChanged(_preferences, "server3", ntp3);
  } else {
    PreferencesUpdater::removeIfExists(_preferences, "server3");
  }
  const char* ntpTz = form.getArg("ntp_timezone");
  PreferencesUpdater::putStringBytesIfChanged(_preferences, "tz", ntpTz);
  if (form.hasArg("ntp_sync_interval")) {
    int syncInt = atoi(form.getArg("ntp_sync_interval"));
    PreferencesUpdater::putUIntIfChanged(
      _preferences, "syncInt", syncInt > 0 ? static_cast<uint32_t>(syncInt) : 15);
  }
  _preferences.end();
}
