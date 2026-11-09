#pragma once

#include "StandardAudioModule.h"

class Esp32StandardAudioModule : public StandardAudioModule {
public:
  using StandardAudioModule::StandardAudioModule;
  void setup() override;
};
