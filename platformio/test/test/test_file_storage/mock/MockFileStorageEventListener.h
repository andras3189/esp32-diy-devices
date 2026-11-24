#pragma once

#include <gmock/gmock.h>

#include "FileStorageEventListener.h"

class MockFileStorageEventListener : public FileStorageEventListener {
public:
  MOCK_METHOD(void, onFileStorageStateChanged, (), (override));
  MOCK_METHOD(void, onUploadRemainingChanged, (), (override));
};
