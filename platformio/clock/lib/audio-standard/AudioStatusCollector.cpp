#include "AudioStatusCollector.h"

AudioStatusCollector::AudioStatusCollector(AudioModule& audioModule) : _audioModule(audioModule) {
}

void AudioStatusCollector::getStatus(JsonDocument& doc) {
  doc["audio"]["volume"] = _audioModule.getVolume();
  doc["audio"]["playState"] = _audioModule.getPlayState();
  doc["audio"]["downloadState"] = _audioModule.getDownloadState();
  doc["audio"]["bufferUsed"] = _audioModule.getBufferUsed();
}
