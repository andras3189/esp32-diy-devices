#pragma once

#include <gmock/gmock.h>

#include "dataStream/DataStream.h"

class MockDataStream : public DataStream {
public:
  MOCK_METHOD(int, openStream, (int startOffset), (override));
  MOCK_METHOD(bool, isConnected, (), (override));
  MOCK_METHOD(size_t, getAvailable, (), (const, override));
  MOCK_METHOD(int, read, (uint8_t* target, size_t bytesToRead), (override));
  MOCK_METHOD(void, closeStream, (), (override));
};
