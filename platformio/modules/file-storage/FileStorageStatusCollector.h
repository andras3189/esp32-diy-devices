#pragma once

#include <ArduinoJson.h>

#include "FileStorageModule.h"
#include "collector/StatusCollector.h"
#include "fileSystem/FileSystem.h"

class FileStorageStatusCollector : public StatusCollector {
public:
  explicit FileStorageStatusCollector(FileStorageModule& module, FileSystem& fileSystem);

  void getStatus(JsonDocument& doc) override;

private:
  FileStorageModule& _module;
  FileSystem& _fileSystem;
};
