#include "MqttGeneralEventListener.h"

MqttGeneralEventListener::MqttGeneralEventListener(MqttModule& mqttModule,
                                                   StatusCollector** statusCollectors,
                                                   size_t statusCollectorCount,
                                                   TelemetryCollector** telemetryCollectors,
                                                   size_t telemetryCollectorCount)
    : _mqttModule(mqttModule),
      _statusCollectors(statusCollectors),
      _statusCollectorCount(statusCollectorCount),
      _telemetryCollectors(telemetryCollectors),
      _telemetryCollectorCount(telemetryCollectorCount) {}

void MqttGeneralEventListener::onStatusUpdateRequested() {
  JsonDocument doc;

  if (_statusCollectors != nullptr) {
    for (size_t i = 0; i < _statusCollectorCount; ++i) {
      if (_statusCollectors[i] != nullptr) {
        _statusCollectors[i]->getStatus(doc);
      }
    }
  }

  char statusPayload[512];
  serializeJson(doc, statusPayload);
  _mqttModule.sendMqttMessageSilent("status", statusPayload);
}

void MqttGeneralEventListener::onTelemetryUpdateRequested() {
  JsonDocument doc;

  if (_telemetryCollectors != nullptr) {
    for (size_t i = 0; i < _telemetryCollectorCount; ++i) {
      if (_telemetryCollectors[i] != nullptr) {
        _telemetryCollectors[i]->getTelemetry(doc);
      }
    }
  }

  char payload[512];
  serializeJson(doc, payload);
  _mqttModule.sendMqttMessageSilent("telemetry", payload);
}
