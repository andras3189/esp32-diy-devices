#pragma once

#include <memory>

#include "FileStorageModule.h"

class Esp32FileStorageModule : public FileStorageModule {
public:
  explicit Esp32FileStorageModule(Logger& logger) : FileStorageModule(logger) {}

protected:
  std::unique_ptr<DataStream> createDataStream(const char* url) override;
};
