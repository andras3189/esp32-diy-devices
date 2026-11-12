#include "Esp32StandardAudioModule.h"

#include <LittleFS.h>

#include "dataStream/FileDataStream.h"
#include "dataStream/HttpDataStream.h"

void Esp32StandardAudioModule::setup() {
  StandardAudioModule::setup();
  LittleFS.begin();
}

std::unique_ptr<DataStream> Esp32StandardAudioModule::createDataStream(DownloadSource source, const char* path) {
  switch (source) {
  case DownloadSource::FILE:
    return std::make_unique<FileDataStream>(path);
  case DownloadSource::HOST:
    return std::make_unique<HttpDataStream>(path);
  case DownloadSource::EMPTY:
  default:
    return nullptr;
  }
}

RingBuffer& Esp32StandardAudioModule::getRingBuffer() {
  return _ringBuffer;
}

const RingBuffer& Esp32StandardAudioModule::getRingBuffer() const {
  return _ringBuffer;
}

void Esp32StandardAudioModule::taskDelay(uint32_t ms) {
  vTaskDelay(pdMS_TO_TICKS(ms));
}

