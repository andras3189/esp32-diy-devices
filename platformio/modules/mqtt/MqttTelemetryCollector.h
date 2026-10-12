#pragma once

#include <ArduinoJson.h>

#include "MqttModule.h"
#include "TelemetryCollector.h"

class MqttTelemetryCollector : public TelemetryCollector {

public:
  explicit MqttTelemetryCollector(MqttModule& mqttModule);
  void getTelemetry(JsonDocument& doc) override;

private:
  MqttModule& _mqttModule;
};
