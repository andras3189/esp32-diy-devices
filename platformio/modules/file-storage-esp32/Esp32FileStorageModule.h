#pragma once

#include <memory>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "FileStorageModule.h"

class Esp32FileStorageModule : public FileStorageModule {
public:
  explicit Esp32FileStorageModule(FileSystem& fileSystem, TimeProvider& timeProvider, Logger& logger)
      : FileStorageModule(fileSystem, timeProvider, logger) {}
  ~Esp32FileStorageModule() override;

protected:
  std::unique_ptr<DataStream> createDataStream(const char* url) override;
  void initTasks() override;
  void notifyTasks() override;
  void taskDelay(uint32_t ms) override;
  void feedWatchdog() override;

private:
  TaskHandle_t _taskHandle = nullptr;

  void runTask(void* arg);
};
