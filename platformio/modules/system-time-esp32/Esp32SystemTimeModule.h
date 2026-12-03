#pragma once

#include <WiFiUdp.h>
#include <sys/time.h>

#include "SystemTimeModule.h"

class Esp32SystemTimeModule : public SystemTimeModule {
public:
  Esp32SystemTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
      : SystemTimeModule(preferences, timeProvider, logger) {}
  ~Esp32SystemTimeModule() override;

protected:
  void startBuiltinNtp(
      uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) override;
  bool isNetworkConnected() const override;
  bool resolveHost(const char* host, uint32_t& outIp) override;
  bool beginUdp(uint16_t localPort) override;
  void stopUdp() override;
  bool sendUdpPacket(uint32_t targetIp, uint16_t port, const uint8_t* data, size_t len) override;
  int readUdpPacket(uint8_t* buf, size_t maxLen) override;

private:
  static void onBuiltinTimeSync(struct timeval* tv);

  WiFiUDP _udp;
};
