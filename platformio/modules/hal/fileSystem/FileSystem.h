#pragma once

#include <stddef.h>
#include <stdint.h>

class FileSystem {
public:
  virtual ~FileSystem() = default;

  virtual bool begin(bool formatOnFail = false) = 0;
  virtual size_t totalBytes() = 0;
  virtual size_t usedBytes() = 0;
  virtual bool exists(const char* path) = 0;
  virtual bool remove(const char* path) = 0;

  virtual bool openWrite(const char* path) = 0;
  virtual size_t write(const uint8_t* buf, size_t size) = 0;
  virtual void closeWrite() = 0;

  virtual bool openDir(const char* path) = 0;
  virtual bool nextFile(const char** name, size_t* size) = 0;
  virtual void closeDir() = 0;
};
