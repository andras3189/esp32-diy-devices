#pragma once

#include <memory>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "StandardAudioModule.h"
#include "ringBuffer/EspRingBuffer.h"

class Esp32StandardAudioModule : public StandardAudioModule {
public:
  Esp32StandardAudioModule(
      const StandardAudioConfig& config,
      AudioOutput& output,
      AudioSampleProcessor& sampleProcessor,
      PreferencesStorage& preferences,
      TimeProvider& timeProvider,
      Logger& logger)
      : StandardAudioModule(config, output, sampleProcessor, preferences, timeProvider, logger), _ringBuffer(logger) {}
  void setup() override;

protected:
  std::unique_ptr<DataStream> createDataStream(DownloadSource source, const char* path) override;
  RingBuffer& getRingBuffer() override;
  const RingBuffer& getRingBuffer() const override;
  void initTasks() override;
  void notifyTasks() override;
  void taskDelay(uint32_t ms) override;
  void feedWatchdog() override;
  void lockState() const override {
    portENTER_CRITICAL(&_stateMux);
  }
  void unlockState() const override {
    portEXIT_CRITICAL(&_stateMux);
  }

private:
  EspRingBuffer _ringBuffer;
  TaskHandle_t _downloadTaskHandle = NULL;
  TaskHandle_t _audioTaskHandle = NULL;
  mutable portMUX_TYPE _stateMux = portMUX_INITIALIZER_UNLOCKED;

  void downloadTask(void* arg);
  void audioTask(void* arg);
};
