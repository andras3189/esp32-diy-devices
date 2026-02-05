#pragma once

#include <ArduinoJson.h>

#include "AudioModule.h"

class AudioStatusCollector {

public:
  AudioStatusCollector(AudioModule& audioModule);
  void getStatus(JsonDocument& doc);

private:
  AudioModule& _audioModule;
};
