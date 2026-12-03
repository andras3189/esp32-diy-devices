#include "Esp32SystemTimeModule.h"

#include <Arduino.h>
#include <WiFi.h>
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

bool Esp32SystemTimeModule::isNetworkConnected() const {
  return WiFi.status() == WL_CONNECTED;
}

bool Esp32SystemTimeModule::resolveHost(const char* host, uint32_t& outIp) {
  IPAddress resolvedIp;
  if (!resolvedIp.fromString(host) && WiFi.hostByName(host, resolvedIp) != 1) {
    return false;
  }
  outIp = static_cast<uint32_t>(resolvedIp);
  return outIp != 0;
}

bool Esp32SystemTimeModule::beginUdp(uint16_t localPort) {
  return _udp.begin(localPort) == 1;
}

void Esp32SystemTimeModule::stopUdp() {
  _udp.stop();
}

bool Esp32SystemTimeModule::sendUdpPacket(
    uint32_t targetIp, uint16_t port, const uint8_t* data, size_t len) {
  if (_udp.beginPacket(IPAddress(targetIp), port) != 1) {
    return false;
  }
  _udp.write(data, len);
  return _udp.endPacket() == 1;
}

int Esp32SystemTimeModule::readUdpPacket(uint8_t* buf, size_t maxLen) {
  int packetSize = _udp.parsePacket();
  if (packetSize <= 0) {
    return 0;
  }
  if (buf != nullptr && maxLen > 0) {
    size_t toRead = static_cast<size_t>(packetSize) < maxLen ? static_cast<size_t>(packetSize) : maxLen;
    _udp.read(buf, toRead);
  }
  _udp.flush();
  return packetSize;
}
