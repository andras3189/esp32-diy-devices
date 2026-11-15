#pragma once

#include <gmock/gmock.h>

#include "preferences/PreferencesStorage.h"

class MockPreferencesStorage : public PreferencesStorage {
public:
  MOCK_METHOD(bool, begin, (const char* name, bool readOnly), (override));
  MOCK_METHOD(void, end, (), (override));
  MOCK_METHOD(uint32_t, getUInt, (const char* key, uint32_t defaultValue), (override));
  MOCK_METHOD(size_t, putUInt, (const char* key, uint32_t value), (override));
};
