#pragma once

#include <ArduinoJson.h>

#include "AudioModule.h"
#include "StatusCollector.h"

class AudioStatusCollector : public StatusCollector {

public:
  AudioStatusCollector(AudioModule& audioModule);
  void getStatus(JsonDocument& doc) override;

private:
  AudioModule& _audioModule;
};
