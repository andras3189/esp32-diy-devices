#pragma once

#include "FileStorageEventListener.h"
#include "FileStorageStatusCollector.h"
#include "mqtt/MqttPublisher.h"

class MqttFileStorageEventListener : public FileStorageEventListener {
public:
  explicit MqttFileStorageEventListener(MqttPublisher& mqttPublisher, FileStorageStatusCollector& statusCollector);

  void onFileStorageStateChanged() override;
  void onUploadRemainingChanged() override;
  void loop();

private:
  MqttPublisher& _mqttPublisher;
  FileStorageStatusCollector& _statusCollector;
  volatile bool _pendingStatusUpdate = false;

  void sendStatusUpdate();
};
