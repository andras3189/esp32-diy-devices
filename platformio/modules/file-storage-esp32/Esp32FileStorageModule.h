#pragma once

#include <memory>

#include "FileStorageModule.h"

class Esp32FileStorageModule : public FileStorageModule {
public:
  explicit Esp32FileStorageModule(FileSystem& fileSystem, TimeProvider& timeProvider, Logger& logger)
      : FileStorageModule(fileSystem, timeProvider, logger) {}

protected:
  std::unique_ptr<DataStream> createDataStream(const char* url) override;
};
