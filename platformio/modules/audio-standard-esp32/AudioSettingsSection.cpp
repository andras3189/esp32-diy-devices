#include "AudioSettingsSection.h"
#include <cinttypes>

#include <stdio.h>
#include <stdlib.h>

#include "http/HtmlChunkWriter.h"
#include "preferences/PreferencesUpdater.h"

void AudioSettingsSection::renderHtml(httpd_req_t* req, Language lang) {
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

  char numBuf[16];
  HtmlChunkWriter::sendChunk(req, R"rawhtml(

      <h3>)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::audioHeader(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</h3>
      <label for="audio_file_prebuffer_size">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::audioFilePrebufferSizeLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="number" id="audio_file_prebuffer_size" name="audio_file_prebuffer_size" min="0" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%" PRIu32, audioFilePrebufferMs);
  HtmlChunkWriter::sendChunk(req, numBuf);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">

      <label for="audio_host_prebuffer_size">)rawhtml");
  HtmlChunkWriter::sendChunk(req, Messages::audioHostPrebufferSizeLabel(lang));
  HtmlChunkWriter::sendChunk(req, R"rawhtml(</label>
      <input type="number" id="audio_host_prebuffer_size" name="audio_host_prebuffer_size" min="0" value=")rawhtml");

  snprintf(numBuf, sizeof(numBuf), "%" PRIu32, audioHostPrebufferMs);
  HtmlChunkWriter::sendChunk(req, numBuf);
  HtmlChunkWriter::sendChunk(req, R"rawhtml(">)rawhtml");
}

void AudioSettingsSection::save(const HttpFormParser& form) {
  _preferences.begin("standardaudio", false);

  if (form.hasArg("audio_file_prebuffer_size")) {
    const char* filePrebuf = form.getArg("audio_file_prebuffer_size");
    if (filePrebuf[0] != '\0') {
      long val = atol(filePrebuf);
      if (val >= 0) {
        PreferencesUpdater::putUIntIfChanged(
            _preferences, "filePrebufferMs", static_cast<uint32_t>(val));
      }
    } else {
      PreferencesUpdater::removeIfExists(_preferences, "filePrebufferMs");
    }
  }

  if (form.hasArg("audio_host_prebuffer_size")) {
    const char* hostPrebuf = form.getArg("audio_host_prebuffer_size");
    if (hostPrebuf[0] != '\0') {
      long val = atol(hostPrebuf);
      if (val >= 0) {
        PreferencesUpdater::putUIntIfChanged(
            _preferences, "hostPrebufferMs", static_cast<uint32_t>(val));
      }
    } else {
      PreferencesUpdater::removeIfExists(_preferences, "hostPrebufferMs");
    }
  }

  _preferences.end();
}
