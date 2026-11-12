#pragma once

#include <memory>

#include "StandardAudioModule.h"
#include "ringBuffer/EspRingBuffer.h"

class Esp32StandardAudioModule : public StandardAudioModule {
public:
  Esp32StandardAudioModule(const StandardAudioConfig& config, AudioOutput& output, Logger& logger)
      : StandardAudioModule(config, output, logger), _ringBuffer(logger) {}
  void setup() override;

protected:
  std::unique_ptr<DataStream> createDataStream(DownloadSource source, const char* path) override;
  RingBuffer& getRingBuffer() override;
  const RingBuffer& getRingBuffer() const override;
  void taskDelay(uint32_t ms) override;

private:
  EspRingBuffer _ringBuffer;
};
