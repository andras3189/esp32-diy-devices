#include "Esp32SystemTimeModule.h"

#include <Arduino.h>
#include <errno.h>
#include <esp_sntp.h>
#include <esp_timer.h>
#include <lwip/inet.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>
#include <string.h>
#include <unistd.h>

namespace {

Esp32SystemTimeModule* s_builtinSyncInstance = nullptr;

} // namespace

Esp32SystemTimeModule::~Esp32SystemTimeModule() {
  if (s_builtinSyncInstance == this) {
    s_builtinSyncInstance = nullptr;
  }
  if (_syncTaskHandle != nullptr) {
    vTaskDelete(_syncTaskHandle);
    _syncTaskHandle = nullptr;
  }
  closeNtpSocket();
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

void Esp32SystemTimeModule::startSyncTask() {
  if (_syncTaskHandle != nullptr) {
    return;
  }
  xTaskCreatePinnedToCore(
      syncTaskEntry, "ntpSync", SYNC_TASK_STACK_SIZE, this, SYNC_TASK_PRIORITY, &_syncTaskHandle, SYNC_TASK_CORE);
}

void Esp32SystemTimeModule::syncTaskEntry(void* arg) {
  Esp32SystemTimeModule* self = static_cast<Esp32SystemTimeModule*>(arg);
  while (true) {
    uint32_t nextDelayMs = self->runSyncIteration();
    vTaskDelay(pdMS_TO_TICKS(nextDelayMs));
  }
}

bool Esp32SystemTimeModule::resolveHost(const char* host, uint32_t& outIp) {
  struct in_addr addr;
  if (inet_aton(host, &addr) != 0) {
    outIp = addr.s_addr;
    return outIp != 0;
  }

  struct addrinfo hints;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  struct addrinfo* result = nullptr;
  if (getaddrinfo(host, nullptr, &hints, &result) != 0 || result == nullptr) {
    return false;
  }
  outIp = reinterpret_cast<struct sockaddr_in*>(result->ai_addr)->sin_addr.s_addr;
  freeaddrinfo(result);
  return outIp != 0;
}

bool Esp32SystemTimeModule::openNtpSocket() {
  closeNtpSocket();
  _socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  return _socket >= 0;
}

void Esp32SystemTimeModule::closeNtpSocket() {
  if (_socket >= 0) {
    close(_socket);
    _socket = -1;
  }
}

bool Esp32SystemTimeModule::ntpSend(uint32_t targetIp, const uint8_t* data, size_t len, int64_t& outT1Us) {
  if (_socket < 0) {
    return false;
  }
  struct sockaddr_in dest;
  memset(&dest, 0, sizeof(dest));
  dest.sin_family = AF_INET;
  dest.sin_port = htons(NTP_PORT);
  dest.sin_addr.s_addr = targetIp;

  outT1Us = esp_timer_get_time();
  int sent = sendto(_socket, data, len, 0, reinterpret_cast<struct sockaddr*>(&dest), sizeof(dest));
  return sent == static_cast<int>(len);
}

int Esp32SystemTimeModule::ntpReceive(uint8_t* buf, size_t maxLen, uint32_t timeoutMs, int64_t& outT4Us) {
  if (_socket < 0) {
    return -1;
  }
  struct timeval tv;
  tv.tv_sec = static_cast<time_t>(timeoutMs / 1000U);
  tv.tv_usec = static_cast<suseconds_t>((timeoutMs % 1000U) * 1000U);
  setsockopt(_socket, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

  int len = recvfrom(_socket, buf, maxLen, 0, nullptr, nullptr);
  outT4Us = esp_timer_get_time();
  if (len < 0) {
    return (errno == EAGAIN || errno == EWOULDBLOCK) ? 0 : -1;
  }
  return len;
}

void Esp32SystemTimeModule::lockState() const {
  portENTER_CRITICAL(&_stateMux);
}

void Esp32SystemTimeModule::unlockState() const {
  portEXIT_CRITICAL(&_stateMux);
}
