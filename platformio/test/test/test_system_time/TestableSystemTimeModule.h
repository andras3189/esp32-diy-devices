#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "SystemTimeModule.h"

class TestableSystemTimeModule : public SystemTimeModule {
public:
  struct BuiltinNtpCall {
    uint32_t syncIntervalMs = 0;
    bool hasServer1 = false;
    std::string server1;
    bool hasServer2 = false;
    std::string server2;
    bool hasServer3 = false;
    std::string server3;
  };

  struct SentPacket {
    uint32_t targetIp = 0;
    uint16_t port = 0;
    std::vector<uint8_t> data;
  };

  using SendHook = std::function<void(const SentPacket&)>;

  using SystemTimeModule::getBaselineRttUs;
  using SystemTimeModule::getBestRttUs;
  using SystemTimeModule::getConsecutiveRttSkips;
  using SystemTimeModule::getCurrentServerSlot;
  using SystemTimeModule::getSampleIndex;
  using SystemTimeModule::getSyncState;
  using SystemTimeModule::notifyBuiltinSync;
  using SystemTimeModule::ntpBytesToUnixUs;
  using SystemTimeModule::SyncState;
  using SystemTimeModule::unixUsToNtpBytes;

  TestableSystemTimeModule(PreferencesStorage& preferences, TimeProvider& timeProvider, Logger& logger)
      : SystemTimeModule(preferences, timeProvider, logger) {}

  void setNetworkConnected(bool connected) {
    _networkConnected = connected;
  }

  void setDnsMapping(const std::string& host, uint32_t ip) {
    _dnsTable[host] = ip;
  }

  void removeDnsMapping(const std::string& host) {
    _dnsTable.erase(host);
  }

  void setBeginUdpResult(bool result) {
    _beginUdpResult = result;
  }

  void setOnSendPacket(SendHook hook) {
    _onSendPacket = std::move(hook);
  }

  void enqueueIncomingPacket(const std::vector<uint8_t>& packet) {
    _incomingPackets.push_back(packet);
  }

  const std::vector<BuiltinNtpCall>& getBuiltinNtpCalls() const {
    return _builtinNtpCalls;
  }

  const std::vector<SentPacket>& getSentPackets() const {
    return _sentPackets;
  }

  void clearSentPackets() {
    _sentPackets.clear();
  }

  bool isUdpOpen() const {
    return _udpOpen;
  }

  int getBeginUdpCallCount() const {
    return _beginUdpCalls;
  }

  int getResolveCallCount() const {
    return _resolveCalls;
  }

  int getStopUdpCallCount() const {
    return _stopUdpCalls;
  }

  static void encodeFullNtpTimestamp(int64_t unixUs, uint8_t* out) {
    static constexpr uint64_t kNtpUnixEpochDiff = 2208988800ULL;
    uint64_t unixSec = (unixUs > 0) ? static_cast<uint64_t>(unixUs / 1000000LL) : 0ULL;
    uint64_t usec = (unixUs > 0) ? static_cast<uint64_t>(unixUs % 1000000LL) : 0ULL;

    uint32_t ntpSec = static_cast<uint32_t>(unixSec + kNtpUnixEpochDiff);
    uint32_t ntpFrac = static_cast<uint32_t>(((usec << 32) + 500000ULL) / 1000000ULL);

    out[0] = static_cast<uint8_t>((ntpSec >> 24) & 0xFF);
    out[1] = static_cast<uint8_t>((ntpSec >> 16) & 0xFF);
    out[2] = static_cast<uint8_t>((ntpSec >> 8) & 0xFF);
    out[3] = static_cast<uint8_t>(ntpSec & 0xFF);
    out[4] = static_cast<uint8_t>((ntpFrac >> 24) & 0xFF);
    out[5] = static_cast<uint8_t>((ntpFrac >> 16) & 0xFF);
    out[6] = static_cast<uint8_t>((ntpFrac >> 8) & 0xFF);
    out[7] = static_cast<uint8_t>(ntpFrac & 0xFF);
  }

  static std::vector<uint8_t> buildServerReply(
      const std::vector<uint8_t>& requestPacket,
      int64_t t2Us,
      int64_t t3Us,
      uint8_t mode = 4,
      uint8_t stratum = 2,
      uint8_t li = 0) {
    std::vector<uint8_t> reply(NTP_PACKET_SIZE, 0);
    reply[0] = static_cast<uint8_t>(((li & 0x03U) << 6) | (4U << 3) | (mode & 0x07U)); // LI, VN=4, Mode
    reply[1] = stratum;
    if (requestPacket.size() >= NTP_PACKET_SIZE) {
      std::memcpy(&reply[24], &requestPacket[40], 8);
    }
    encodeFullNtpTimestamp(t2Us, &reply[32]);
    encodeFullNtpTimestamp(t3Us, &reply[40]);
    return reply;
  }

protected:
  void startBuiltinNtp(
      uint32_t syncIntervalMs, const char* server1, const char* server2, const char* server3) override {
    BuiltinNtpCall call;
    call.syncIntervalMs = syncIntervalMs;
    call.hasServer1 = (server1 != nullptr);
    if (server1 != nullptr) {
      call.server1 = server1;
    }
    call.hasServer2 = (server2 != nullptr);
    if (server2 != nullptr) {
      call.server2 = server2;
    }
    call.hasServer3 = (server3 != nullptr);
    if (server3 != nullptr) {
      call.server3 = server3;
    }
    _builtinNtpCalls.push_back(call);
  }

  bool isNetworkConnected() const override {
    return _networkConnected;
  }

  bool resolveHost(const char* host, uint32_t& outIp) override {
    _resolveCalls++;
    if (host == nullptr) {
      return false;
    }
    auto it = _dnsTable.find(host);
    if (it == _dnsTable.end() || it->second == 0) {
      return false;
    }
    outIp = it->second;
    return true;
  }

  bool beginUdp(uint16_t localPort) override {
    (void)localPort;
    _beginUdpCalls++;
    if (!_beginUdpResult) {
      return false;
    }
    _udpOpen = true;
    return true;
  }

  void stopUdp() override {
    _stopUdpCalls++;
    _udpOpen = false;
  }

  bool sendUdpPacket(uint32_t targetIp, uint16_t port, const uint8_t* data, size_t len) override {
    SentPacket pkt;
    pkt.targetIp = targetIp;
    pkt.port = port;
    pkt.data.assign(data, data + len);
    _sentPackets.push_back(pkt);
    if (_onSendPacket) {
      _onSendPacket(_sentPackets.back());
    }
    return true;
  }

  int readUdpPacket(uint8_t* buf, size_t maxLen) override {
    if (_incomingPackets.empty()) {
      return 0;
    }
    std::vector<uint8_t> pkt = std::move(_incomingPackets.front());
    _incomingPackets.pop_front();
    if (buf != nullptr && maxLen > 0 && !pkt.empty()) {
      size_t toCopy = std::min(pkt.size(), maxLen);
      std::memcpy(buf, pkt.data(), toCopy);
    }
    return static_cast<int>(pkt.size());
  }

private:
  bool _networkConnected = true;
  bool _beginUdpResult = true;
  bool _udpOpen = false;
  int _beginUdpCalls = 0;
  int _stopUdpCalls = 0;
  int _resolveCalls = 0;
  std::map<std::string, uint32_t> _dnsTable;
  std::vector<BuiltinNtpCall> _builtinNtpCalls;
  std::vector<SentPacket> _sentPackets;
  std::deque<std::vector<uint8_t>> _incomingPackets;
  SendHook _onSendPacket;
};
