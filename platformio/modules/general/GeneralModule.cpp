#include "GeneralModule.h"

#include "ota/OtaAppValidator.h"

GeneralModule::GeneralModule(const GeneralConfig& config, Logger& logger) : _config(config), _logger(logger) {}

void GeneralModule::setup() {
  _lastTelemetrySendMillis = millis();
}

void GeneralModule::loop(bool isMqttConnected) {
  if (!_initialStatusSent && isMqttConnected) {
    triggerStatusUpdate();
    triggerTelemetryUpdate();
    _initialStatusSent = true;
  }

  if (millis() - _lastTelemetrySendMillis > _config.telemetrySendFrequency) {
    if (isMqttConnected) {
      triggerTelemetryUpdate();
    }
    _lastTelemetrySendMillis = millis();
  }
}

void GeneralModule::setEventListener(GeneralEventListener* listener) {
  _eventListener = listener;
}

void GeneralModule::triggerStatusUpdate() {
  if (_eventListener != nullptr) {
    _eventListener->onStatusUpdateRequested();
  }
}

void GeneralModule::triggerTelemetryUpdate() {
  if (_eventListener != nullptr) {
    _eventListener->onTelemetryUpdateRequested();
  }
}

void GeneralModule::restart() {
  // A pending OTA firmware must not be rolled back by its own planned restart; MQTT worked
  markRunningAppValid(_logger);
  if (_eventListener != nullptr) {
    _eventListener->onRestartRequested();
  }
  ESP.restart();
}
