#include "AudioStatusCollector.h"

AudioStatusCollector::AudioStatusCollector(AudioModule& audioModule) : _audioModule(audioModule) {
}

void AudioStatusCollector::getStatus(JsonDocument& doc) {
  JsonObject audio = doc["audio"].to<JsonObject>();
  JsonArray volumeArray = audio["volume"].to<JsonArray>();
  
  for (uint8_t i = 0; i < _audioModule.getSinkCount(); i++) {
    volumeArray.add(_audioModule.getVolume(i));
  }

  doc["audio"]["playState"] = _audioModule.getPlayState();
  doc["audio"]["downloadState"] = _audioModule.getDownloadState();
  doc["audio"]["bufferUsed"] = _audioModule.getBufferUsed();
  doc["audio"]["paused"] = _audioModule.isPaused();
}
