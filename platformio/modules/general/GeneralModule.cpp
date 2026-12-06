#include "GeneralModule.h"

#include <esp_timer.h>

#include "ota/OtaAppValidator.h"

GeneralModule::GeneralModule() : _config{} {}

GeneralModule::GeneralModule(const GeneralConfig& config) : _config(config) {}

void GeneralModule::setup() {
  _lastTelemetrySendMillis = millis();
  _hasLastLoopMicros = false;
  _lastLoopMicros = 0;
  _slowLoopCount = 0;
}

void GeneralModule::loop(bool isMqttConnected) {
  int64_t nowUs = esp_timer_get_time();
  if (_hasLastLoopMicros) {
    if (nowUs >= _lastLoopMicros && static_cast<uint64_t>(nowUs - _lastLoopMicros) >= _config.slowLoopThresholdUs) {
      _slowLoopCount++;
    }
  } else {
    _hasLastLoopMicros = true;
  }
  _lastLoopMicros = nowUs;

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
  markRunningAppValid();
  if (_eventListener != nullptr) {
    _eventListener->onRestartRequested();
  }
  ESP.restart();
}

uint32_t GeneralModule::getSlowLoopCount() const {
  return _slowLoopCount;
}
