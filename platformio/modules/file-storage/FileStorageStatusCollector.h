#pragma once

#include <ArduinoJson.h>
#include <LittleFS.h>

#include "FileStorageModule.h"
#include "collector/StatusCollector.h"

class FileStorageStatusCollector : public StatusCollector {
public:
  explicit FileStorageStatusCollector(FileStorageModule& module);

  void getStatus(JsonDocument& doc) override;

private:
  FileStorageModule& _module;
};
