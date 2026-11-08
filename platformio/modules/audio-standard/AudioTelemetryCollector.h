#pragma once

#include <ArduinoJson.h>

#include "AudioModule.h"
#include "collector/TelemetryCollector.h"

class AudioTelemetryCollector : public TelemetryCollector {

public:
  explicit AudioTelemetryCollector(AudioModule& audioModule);
  void getTelemetry(JsonDocument& doc) override;

private:
  AudioModule& _audioModule;
};
