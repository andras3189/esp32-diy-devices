#include "Esp32SystemTimeModule.h"

#include <Arduino.h>
#include <esp_sntp.h>

namespace {

Esp32SystemTimeModule* s_builtinSyncInstance = nullptr;

} // namespace

Esp32SystemTimeModule::~Esp32SystemTimeModule() {
  if (s_builtinSyncInstance == this) {
    s_builtinSyncInstance = nullptr;
  }
}

void Esp32SystemTimeModule::onBuiltinTimeSync(struct timeval* tv) {
  if (s_builtinSyncInstance == nullptr || tv == nullptr) {
    return;
  }
  int64_t syncTimeUs = static_cast<int64_t>(tv->tv_sec) * 1000000LL + tv->tv_usec;
  s_builtinSyncInstance->notifyBuiltinSync(syncTimeUs);
}

void Esp32SystemTimeModule::startBuiltinNtp(
    uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) {
  s_builtinSyncInstance = this;
  sntp_set_time_sync_notification_cb(onBuiltinTimeSync);
  sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
  sntp_set_sync_interval(syncIntervalMs);
  configTime(0, 0, server1, server2, server3);
}

void Esp32SystemTimeModule::lockState() const {
  portENTER_CRITICAL(&_stateMux);
}

void Esp32SystemTimeModule::unlockState() const {
  portEXIT_CRITICAL(&_stateMux);
}
