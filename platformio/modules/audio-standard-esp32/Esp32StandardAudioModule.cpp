#include "Esp32StandardAudioModule.h"

#include <LittleFS.h>

#include "dataStream/FileDataStream.h"
#include "dataStream/HttpDataStream.h"
#include "watchdog/TaskWatchdog.h"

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

void Esp32StandardAudioModule::initTasks() {
  xTaskCreatePinnedToCore(
      [](void* arg) { ((Esp32StandardAudioModule*)arg)->downloadTask(arg); },
      "downloadTask",
      8192,
      this,
      5,
      &_downloadTaskHandle,
      0);

  xTaskCreatePinnedToCore(
      [](void* arg) { ((Esp32StandardAudioModule*)arg)->audioTask(arg); },
      "audioTask",
      20480, // minimp3 needs ~15KB stack
      this,
      6,
      &_audioTaskHandle,
      1);
}

void Esp32StandardAudioModule::notifyTasks() {
  xTaskNotifyGive(_downloadTaskHandle);
  xTaskNotifyGive(_audioTaskHandle);
}

void Esp32StandardAudioModule::taskDelay(uint32_t ms) {
  vTaskDelay(pdMS_TO_TICKS(ms));
}

void Esp32StandardAudioModule::feedWatchdog() {
  feedTaskWatchdog();
}

void Esp32StandardAudioModule::downloadTask(void* arg) {
  Esp32StandardAudioModule* self = (Esp32StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    TaskWatchdogScope watchdog;
    self->runDownloadTaskIteration();
  }
}

void Esp32StandardAudioModule::audioTask(void* arg) {
  Esp32StandardAudioModule* self = (Esp32StandardAudioModule*)arg;

  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    TaskWatchdogScope watchdog;
    self->runAudioTaskIteration();
  }
}
