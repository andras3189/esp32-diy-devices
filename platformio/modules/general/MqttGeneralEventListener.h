#pragma once

#include <ArduinoJson.h>

#include "GeneralEventListener.h"
#include "MqttModule.h"
#include "collector/StatusCollector.h"
#include "collector/TelemetryCollector.h"

class MqttGeneralEventListener : public GeneralEventListener {
public:
  MqttGeneralEventListener(MqttModule& mqttModule,
                           StatusCollector** statusCollectors,
                           size_t statusCollectorCount,
                           TelemetryCollector** telemetryCollectors,
                           size_t telemetryCollectorCount);

  void onStatusUpdateRequested() override;
  void onTelemetryUpdateRequested() override;

private:
  MqttModule& _mqttModule;
  StatusCollector** _statusCollectors;
  size_t _statusCollectorCount;
  TelemetryCollector** _telemetryCollectors;
  size_t _telemetryCollectorCount;
};
