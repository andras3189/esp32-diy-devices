#pragma once

#include <ArduinoJson.h>
#include <LittleFS.h>

#include "FileStorageModule.h"

class FileStorageStatusCollector {
public:
  explicit FileStorageStatusCollector(FileStorageModule& module);

  void getStatus(JsonDocument& doc);

private:
  FileStorageModule& _module;
};
