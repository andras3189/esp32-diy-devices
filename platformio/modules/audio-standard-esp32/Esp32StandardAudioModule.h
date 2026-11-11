#pragma once

#include <memory>

#include "StandardAudioModule.h"
#include "ringBuffer/EspRingBuffer.h"

class Esp32StandardAudioModule : public StandardAudioModule {
public:
  using StandardAudioModule::StandardAudioModule;
  void setup() override;

protected:
  std::unique_ptr<DataStream> createDataStream(DownloadSource source, const char* path) override;
  RingBuffer& getRingBuffer() override;
  const RingBuffer& getRingBuffer() const override;

private:
  EspRingBuffer _ringBuffer;
};
