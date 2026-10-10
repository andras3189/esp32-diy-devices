#pragma once

#include "FileStorageEventListener.h"
#include "FileStorageStatusCollector.h"
#include "MqttModule.h"

class MqttFileStorageEventListener : public FileStorageEventListener {
public:
  explicit MqttFileStorageEventListener(MqttModule& mqtt, FileStorageStatusCollector& statusCollector);

  void onFileStorageStateChanged() override;
  void onUploadRemainingChanged() override;
  void loop();

private:
  MqttModule& _mqttModule;
  FileStorageStatusCollector& _statusCollector;
  volatile bool _pendingStatusUpdate = false;

  void sendStatusUpdate();
};
