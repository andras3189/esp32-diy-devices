#pragma once

#include <memory>

#include "StandardAudioModule.h"

class Esp32StandardAudioModule : public StandardAudioModule {
public:
  using StandardAudioModule::StandardAudioModule;
  void setup() override;

protected:
  std::unique_ptr<DataStream> createDataStream(DownloadSource source, const char* path) override;
};
