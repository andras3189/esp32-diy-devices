#pragma once

#include <stdlib.h>
#include <string>
#include <time.h>
#include <vector>

#include "FakeTimeProvider.h"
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

  using SystemTimeModule::notifyBuiltinSync;

  TestableSystemTimeModule(PreferencesStorage& preferences, FakeTimeProvider& timeProvider, Logger& logger)
      : SystemTimeModule(preferences, timeProvider, logger) {}

  const std::vector<BuiltinNtpCall>& getBuiltinNtpCalls() const {
    return _builtinNtpCalls;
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

    // Mimics Arduino's configTime(0, 0, ...), which resets TZ to UTC
    setenv("TZ", "UTC0", 1);
    tzset();
  }

private:
  std::vector<BuiltinNtpCall> _builtinNtpCalls;
};
