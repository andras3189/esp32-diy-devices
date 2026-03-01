#include "AudioStatusCollector.h"

AudioStatusCollector::AudioStatusCollector(AudioModule& audioModule) : _audioModule(audioModule) {
}

void AudioStatusCollector::getStatus(JsonDocument& doc) {
  doc["audio"]["volume"] = _audioModule.getVolume();
  doc["audio"]["playing"] = _audioModule.isPlaying();
  doc["audio"]["bufferUsed"] = _audioModule.getBufferUsed();
}
