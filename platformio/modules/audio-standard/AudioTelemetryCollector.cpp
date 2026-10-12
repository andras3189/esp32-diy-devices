#include "AudioTelemetryCollector.h"

AudioTelemetryCollector::AudioTelemetryCollector(AudioModule& audioModule) : _audioModule(audioModule) {}

void AudioTelemetryCollector::getTelemetry(JsonDocument& doc) {
  doc["audio_buf_errors"] = _audioModule.getBufferReadErrorCount();
}
