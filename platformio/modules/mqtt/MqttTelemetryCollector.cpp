#include "MqttTelemetryCollector.h"

MqttTelemetryCollector::MqttTelemetryCollector(MqttModule& mqttModule) : _mqttModule(mqttModule) {}

void MqttTelemetryCollector::getTelemetry(JsonDocument& doc) {
  doc["name"] = _mqttModule.getBaseMqttTopic();
  doc["mqtt_errors"] = _mqttModule.getMqttErrorCount();
}
