#include "Esp32HighPrecisionTimeModule.h"

#include <errno.h>
#include <esp_timer.h>
#include <lwip/inet.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>
#include <string.h>
#include <unistd.h>

Esp32HighPrecisionTimeModule::~Esp32HighPrecisionTimeModule() {
  if (_syncTaskHandle != nullptr) {
    vTaskDelete(_syncTaskHandle);
    _syncTaskHandle = nullptr;
  }
  closeNtpSocket();
}

void Esp32HighPrecisionTimeModule::startSyncTask() {
  if (_syncTaskHandle != nullptr) {
    return;
  }
  xTaskCreatePinnedToCore(
      syncTaskEntry, "ntpSync", SYNC_TASK_STACK_SIZE, this, SYNC_TASK_PRIORITY, &_syncTaskHandle, SYNC_TASK_CORE);
}

void Esp32HighPrecisionTimeModule::syncTaskEntry(void* arg) {
  Esp32HighPrecisionTimeModule* self = static_cast<Esp32HighPrecisionTimeModule*>(arg);
  while (true) {
    uint32_t nextDelayMs = self->runSyncIteration();
    vTaskDelay(pdMS_TO_TICKS(nextDelayMs));
  }
}

bool Esp32HighPrecisionTimeModule::resolveHost(const char* host, uint32_t& outIp) {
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

bool Esp32HighPrecisionTimeModule::openNtpSocket() {
  closeNtpSocket();
  _socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  return _socket >= 0;
}

void Esp32HighPrecisionTimeModule::closeNtpSocket() {
  if (_socket >= 0) {
    close(_socket);
    _socket = -1;
  }
}

bool Esp32HighPrecisionTimeModule::ntpSend(uint32_t targetIp, const uint8_t* data, size_t len, int64_t& outT1Us) {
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

int Esp32HighPrecisionTimeModule::ntpReceive(uint8_t* buf, size_t maxLen, uint32_t timeoutMs, int64_t& outT4Us) {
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

void Esp32HighPrecisionTimeModule::lockState() const {
  portENTER_CRITICAL(&_stateMux);
}

void Esp32HighPrecisionTimeModule::unlockState() const {
  portEXIT_CRITICAL(&_stateMux);
}
