#include "FileStorageStatusCollector.h"

FileStorageStatusCollector::FileStorageStatusCollector(FileStorageModule& module) : _module(module) {}

void FileStorageStatusCollector::getStatus(JsonDocument& doc) {
  doc["state"] = FileStorageTaskStateUtil::getStateName(_module.getState());
  doc["lastAction"] = _module.getLastAction();
  doc["lastResult"] = _module.getLastResult();
  doc["remaining"] = _module.getUploadRemainingBytes();

  if (_module.getState() == FileStorageTaskState::IDLE) {
    JsonArray files = doc["files"].to<JsonArray>();

    File root = LittleFS.open("/");
    if (root && root.isDirectory()) {
      File file = root.openNextFile();
      while (file) {
        JsonObject fileObj = files.add<JsonObject>();
        fileObj["name"] = file.name();
        fileObj["size"] = file.size();
        file = root.openNextFile();
      }
      root.close();
    }
  }
}
