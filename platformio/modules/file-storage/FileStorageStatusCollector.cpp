#include "FileStorageStatusCollector.h"

FileStorageStatusCollector::FileStorageStatusCollector(FileStorageModule& module, FileSystem& fileSystem)
    : _module(module), _fileSystem(fileSystem) {}

void FileStorageStatusCollector::getStatus(JsonDocument& doc) {
  doc["state"] = FileStorageTaskStateUtil::getStateName(_module.getState());
  doc["lastAction"] = _module.getLastAction();
  doc["lastResult"] = _module.getLastResult();
  doc["remaining"] = _module.getUploadRemainingBytes();

  if (_module.getState() == FileStorageTaskState::IDLE) {
    JsonArray files = doc["files"].to<JsonArray>();

    if (_fileSystem.openDir("/")) {
      const char* name = nullptr;
      size_t size = 0;
      while (_fileSystem.nextFile(&name, &size)) {
        JsonObject fileObj = files.add<JsonObject>();
        fileObj["name"] = name;
        fileObj["size"] = size;
      }
      _fileSystem.closeDir();
    }
  }
}
