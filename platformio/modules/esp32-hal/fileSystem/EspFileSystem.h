#pragma once

#include <LittleFS.h>

#include "fileSystem/FileSystem.h"

class EspFileSystem : public FileSystem {
public:
  bool begin(bool formatOnFail = false) override {
    return LittleFS.begin(formatOnFail);
  }

  size_t totalBytes() override {
    return LittleFS.totalBytes();
  }

  size_t usedBytes() override {
    return LittleFS.usedBytes();
  }

  bool exists(const char* path) override {
    return LittleFS.exists(path);
  }

  bool remove(const char* path) override {
    return LittleFS.remove(path);
  }

  bool openWrite(const char* path) override {
    if (_writeFile) {
      _writeFile.close();
    }
    _writeFile = LittleFS.open(path, FILE_WRITE);
    return static_cast<bool>(_writeFile);
  }

  size_t write(const uint8_t* buf, size_t size) override {
    if (!_writeFile) {
      return 0;
    }
    return _writeFile.write(buf, size);
  }

  void closeWrite() override {
    if (_writeFile) {
      _writeFile.close();
    }
  }

  bool openDir(const char* path) override {
    closeDir();
    _dir = LittleFS.open(path);
    if (!_dir || !_dir.isDirectory()) {
      if (_dir) {
        _dir.close();
      }
      return false;
    }
    return true;
  }

  bool nextFile(const char** name, size_t* size) override {
    if (_currentDirFile) {
      _currentDirFile.close();
    }
    if (!_dir) {
      return false;
    }
    _currentDirFile = _dir.openNextFile();
    if (!_currentDirFile) {
      return false;
    }
    *name = _currentDirFile.name();
    *size = _currentDirFile.size();
    return true;
  }

  void closeDir() override {
    if (_currentDirFile) {
      _currentDirFile.close();
    }
    if (_dir) {
      _dir.close();
    }
  }

private:
  File _writeFile;
  File _dir;
  File _currentDirFile;
};
