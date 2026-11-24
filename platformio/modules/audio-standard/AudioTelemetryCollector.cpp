#include "AudioTelemetryCollector.h"

AudioTelemetryCollector::AudioTelemetryCollector(AudioModule& audioModule) : _audioModule(audioModule) {}

void AudioTelemetryCollector::getTelemetry(JsonDocument& doc) {
  doc["audio_in_errors"] = _audioModule.getBufferWriteErrorCount();
  doc["audio_out_errors"] = _audioModule.getBufferReadErrorCount();
}
