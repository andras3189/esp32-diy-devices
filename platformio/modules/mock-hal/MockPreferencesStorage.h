#pragma once

#include <gmock/gmock.h>

#include "preferences/PreferencesStorage.h"

class MockPreferencesStorage : public PreferencesStorage {
public:
  MOCK_METHOD(bool, begin, (const char* name, bool readOnly), (override));
  MOCK_METHOD(void, end, (), (override));
  MOCK_METHOD(uint8_t, getUChar, (const char* key, uint8_t defaultValue), (override));
  MOCK_METHOD(size_t, putUChar, (const char* key, uint8_t value), (override));
  MOCK_METHOD(uint32_t, getUInt, (const char* key, uint32_t defaultValue), (override));
  MOCK_METHOD(size_t, putUInt, (const char* key, uint32_t value), (override));
  MOCK_METHOD(size_t, getBytes, (const char* key, void* buf, size_t maxLen), (override));
};
