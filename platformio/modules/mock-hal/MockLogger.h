#pragma once

#include "log/Logger.h"
#include <gmock/gmock.h>

class MockLogger : public Logger {
public:
  MOCK_METHOD(void, log, (const char* message), (override));
};
