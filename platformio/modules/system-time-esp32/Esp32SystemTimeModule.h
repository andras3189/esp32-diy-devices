#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sys/time.h>

#include "SystemTimeModule.h"

class Esp32SystemTimeModule : public SystemTimeModule {
public:
  // Above the audio task (6), below the Wi-Fi / lwIP tasks.
  static constexpr UBaseType_t SYNC_TASK_PRIORITY = 7;
  static constexpr uint32_t SYNC_TASK_STACK_SIZE = 6144;
  // Core 0 (with Wi-Fi / lwIP): keeps core 1 free for the audio task, so the sync task cannot delay a
  // precisely timed playback start.
  static constexpr BaseType_t SYNC_TASK_CORE = 0;

  Esp32SystemTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
      : SystemTimeModule(preferences, timeProvider, logger) {}
  ~Esp32SystemTimeModule() override;

protected:
  void startBuiltinNtp(
      uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) override;
  void startSyncTask() override;
  bool resolveHost(const char* host, uint32_t& outIp) override;
  bool openNtpSocket() override;
  void closeNtpSocket() override;
  bool ntpSend(uint32_t targetIp, const uint8_t* data, size_t len, int64_t& outT1Us) override;
  int ntpReceive(uint8_t* buf, size_t maxLen, uint32_t timeoutMs, int64_t& outT4Us) override;
  void lockState() const override;
  void unlockState() const override;

private:
  static void onBuiltinTimeSync(struct timeval* tv);
  static void syncTaskEntry(void* arg);

  int _socket = -1;
  TaskHandle_t _syncTaskHandle = nullptr;
  mutable portMUX_TYPE _stateMux = portMUX_INITIALIZER_UNLOCKED;
};
