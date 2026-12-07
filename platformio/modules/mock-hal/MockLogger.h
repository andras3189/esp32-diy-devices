#pragma once

#include "log/Logger.h"
#include <gmock/gmock.h>

class MockLogger : public Logger {
public:
  MOCK_METHOD(void, log, (LogLevel level, const char* message), (override));
};
