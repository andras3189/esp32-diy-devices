#pragma once

#include <gmock/gmock.h>

#include "fileSystem/FileSystem.h"

class MockFileSystem : public FileSystem {
public:
  MOCK_METHOD(bool, begin, (bool formatOnFail), (override));
  MOCK_METHOD(size_t, totalBytes, (), (override));
  MOCK_METHOD(size_t, usedBytes, (), (override));
  MOCK_METHOD(bool, exists, (const char* path), (override));
  MOCK_METHOD(bool, remove, (const char* path), (override));
  MOCK_METHOD(bool, openWrite, (const char* path), (override));
  MOCK_METHOD(size_t, write, (const uint8_t* buf, size_t size), (override));
  MOCK_METHOD(void, closeWrite, (), (override));
  MOCK_METHOD(bool, openDir, (const char* path), (override));
  MOCK_METHOD(bool, nextFile, (const char** name, size_t* size), (override));
  MOCK_METHOD(void, closeDir, (), (override));
};
