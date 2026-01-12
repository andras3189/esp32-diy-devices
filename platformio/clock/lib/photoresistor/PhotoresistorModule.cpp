#include "PhotoresistorModule.h"

#include "Arduino.h"

PhotoresistorModule::PhotoresistorModule(const PhotoresistorConfig& config) : _config(config) {}

void PhotoresistorModule::loop() {
  unsigned long now = millis();
  if (!_initialized) {
    _initialized = true;
    _lastReadValue = _value = analogRead(_config.inputPin);
    _lastChangeMillis = now;
    _lastEventListenerValue = _value;
    _lastEventListenerCallMillis = now;
    _lastSensorLoop = now;
  } else if (now - _lastSensorLoop > _config.loopInterval) {
    _lastReadValue = analogRead(_config.inputPin);
    if (abs((int)_lastReadValue - (int)_value) > _config.changeThreshold) {
      if (!_changing) {
        _lastChangeStartMillis = now;
      }
      _lastChangeMillis = now;
      _changing = true;
    }
    if (_changing && now - _lastChangeMillis > _config.minDebounceMs) {
      _value = _lastReadValue;
      _changing = false;
    } else if (_changing && now - _lastChangeStartMillis > _config.maxDebounceMs) {
      _value = _lastReadValue;
      _changing = false;
    }

    if (_eventListener) {
      if (now - _lastEventListenerCallMillis > _config.eventListenerCallDebounceMs) {
        if (_lastEventListenerValue != _value) {
          _lastEventListenerValue = _value;
          _lastEventListenerCallMillis = now;
          _eventListener->onValueChanged(_value);
        }
      }
    }
    if (_config.printToSerial) {
      Serial.printf("Photoresistor last read value: %d value: %d sent value: %d\n", _lastReadValue, _value, _lastEventListenerValue);
    }
    _lastSensorLoop = now;
  }
}
