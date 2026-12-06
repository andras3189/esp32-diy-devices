#pragma once

#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "FakeTimeProvider.h"
#include "SystemTimeModule.h"

// SystemTimeModule with a simulated network and NTP server driven by FakeTimeProvider.
//
// Simulated server clock: serverEpochUs = clientMonotonicUs + serverOffsetUs.
// Each ntpReceive() consumes one scripted Exchange; when the script is empty the default exchange is used.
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
    int64_t t1Us = 0;
    std::vector<uint8_t> data;
  };

  struct Exchange {
    enum class Kind : uint8_t {
      REPLY,    // valid server reply with the given one-way delays
      NO_REPLY, // receive times out
      RAW       // returns rawPacket as-is (stale or malformed packet already queued in the socket)
    };
    Kind kind = Kind::REPLY;
    int64_t upDelayUs = 2000;
    int64_t downDelayUs = 2000;
    int64_t serverProcUs = 1000;
    uint8_t mode = 4;
    uint8_t stratum = 2;
    uint8_t li = 0;
    std::vector<uint8_t> rawPacket;

    static Exchange reply(int64_t upDelayUs, int64_t downDelayUs) {
      Exchange e;
      e.upDelayUs = upDelayUs;
      e.downDelayUs = downDelayUs;
      return e;
    }
    static Exchange noReply() {
      Exchange e;
      e.kind = Kind::NO_REPLY;
      return e;
    }
    static Exchange raw(const std::vector<uint8_t>& packet) {
      Exchange e;
      e.kind = Kind::RAW;
      e.rawPacket = packet;
      return e;
    }
  };

  using SystemTimeModule::getFilter;
  using SystemTimeModule::notifyBuiltinSync;
  using SystemTimeModule::ntpBytesToUnixUs;
  using SystemTimeModule::runSyncIteration;

  TestableSystemTimeModule(PreferencesStorage& preferences, FakeTimeProvider& timeProvider, Logger& logger)
      : SystemTimeModule(preferences, timeProvider, logger), _fakeTime(timeProvider) {}

  void setDnsMapping(const std::string& host, uint32_t ip) {
    _dnsTable[host] = ip;
  }

  void setServerOffsetUs(int64_t offsetUs) {
    _serverOffsetUs = offsetUs;
  }

  void setDefaultExchange(const Exchange& exchange) {
    _defaultExchange = exchange;
  }

  void enqueueExchange(const Exchange& exchange) {
    _exchanges.push_back(exchange);
  }

  void enqueueExchanges(const Exchange& exchange, size_t count) {
    for (size_t i = 0; i < count; ++i) {
      _exchanges.push_back(exchange);
    }
  }

  void setOpenSocketResult(bool result) {
    _openSocketResult = result;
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

  int getSyncTaskStartCount() const {
    return _syncTaskStarts;
  }

  int getResolveCallCount() const {
    return _resolveCalls;
  }

  bool isSocketOpen() const {
    return _socketOpen;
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

  void startSyncTask() override {
    _syncTaskStarts++;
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

  bool openNtpSocket() override {
    _socketOpen = _openSocketResult;
    return _openSocketResult;
  }

  void closeNtpSocket() override {
    _socketOpen = false;
  }

  bool ntpSend(uint32_t targetIp, const uint8_t* data, size_t len, int64_t& outT1Us) override {
    outT1Us = _fakeTime.monotonicUs();
    SentPacket packet;
    packet.targetIp = targetIp;
    packet.t1Us = outT1Us;
    packet.data.assign(data, data + len);
    _sentPackets.push_back(packet);
    return true;
  }

  int ntpReceive(uint8_t* buf, size_t maxLen, uint32_t timeoutMs, int64_t& outT4Us) override {
    Exchange exchange = _defaultExchange;
    if (!_exchanges.empty()) {
      exchange = _exchanges.front();
      _exchanges.pop_front();
    }

    std::vector<uint8_t> packet;
    switch (exchange.kind) {
    case Exchange::Kind::NO_REPLY:
      _fakeTime.advanceTimeUs(static_cast<int64_t>(timeoutMs) * 1000LL);
      outT4Us = _fakeTime.monotonicUs();
      return 0;
    case Exchange::Kind::RAW:
      packet = exchange.rawPacket;
      break;
    case Exchange::Kind::REPLY: {
      const SentPacket& request = _sentPackets.back();
      int64_t t2Us = request.t1Us + _serverOffsetUs + exchange.upDelayUs;
      int64_t t3Us = t2Us + exchange.serverProcUs;
      _fakeTime.advanceTimeUs(exchange.upDelayUs + exchange.serverProcUs + exchange.downDelayUs);
      packet = buildServerReply(request.data, t2Us, t3Us, exchange.mode, exchange.stratum, exchange.li);
      break;
    }
    }

    outT4Us = _fakeTime.monotonicUs();
    size_t toCopy = packet.size() < maxLen ? packet.size() : maxLen;
    std::memcpy(buf, packet.data(), toCopy);
    return static_cast<int>(packet.size());
  }

private:
  FakeTimeProvider& _fakeTime;
  int64_t _serverOffsetUs = 0;
  Exchange _defaultExchange = Exchange::noReply();
  std::deque<Exchange> _exchanges;
  bool _openSocketResult = true;
  bool _socketOpen = false;
  int _syncTaskStarts = 0;
  int _resolveCalls = 0;
  std::map<std::string, uint32_t> _dnsTable;
  std::vector<BuiltinNtpCall> _builtinNtpCalls;
  std::vector<SentPacket> _sentPackets;
};
