#include "Esp32FileStorageModule.h"

#include "dataStream/HttpDataStream.h"
#include "watchdog/TaskWatchdog.h"

Esp32FileStorageModule::~Esp32FileStorageModule() {
  if (_taskHandle != nullptr) {
    vTaskDelete(_taskHandle);
    _taskHandle = nullptr;
  }
}

std::unique_ptr<DataStream> Esp32FileStorageModule::createDataStream(const char* url) {
  return std::make_unique<HttpDataStream>(url);
}

void Esp32FileStorageModule::initTasks() {
  xTaskCreatePinnedToCore(
      [](void* arg) { static_cast<Esp32FileStorageModule*>(arg)->runTask(arg); },
      "fsTask",
      8192,
      this,
      5,
      &_taskHandle,
      0);
}

void Esp32FileStorageModule::notifyTasks() {
  if (_taskHandle != nullptr) {
    xTaskNotifyGive(_taskHandle);
  }
}

void Esp32FileStorageModule::taskDelay(uint32_t ms) {
  vTaskDelay(pdMS_TO_TICKS(ms));
}

void Esp32FileStorageModule::feedWatchdog() {
  feedTaskWatchdog();
}

void Esp32FileStorageModule::runTask(void* arg) {
  Esp32FileStorageModule* self = static_cast<Esp32FileStorageModule*>(arg);

  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    TaskWatchdogScope watchdog;
    self->runTaskIteration();
  }
}
