#include "Esp32StandardAudioModule.h"

#include <LittleFS.h>

void Esp32StandardAudioModule::setup() {
  StandardAudioModule::setup();
  LittleFS.begin();
}
