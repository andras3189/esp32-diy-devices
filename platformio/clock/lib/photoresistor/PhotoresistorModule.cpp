#include "PhotoresistorModule.h"

#include "Arduino.h"

PhotoresistorModule::PhotoresistorModule(const PhotoresistorConfig& config) : _config(config) {}

void PhotoresistorModule::loop() {
  unsigned long now = millis();
  if (!_initialized) {
    _initialized = true;
    _previousReadValue = _lastReadValue = _value = analogRead(_config.inputPin);
    _lastChangeMillis = now;
    _lastEventListenerValue = _value;
    _lastEventListenerCallMillis = now;
    _lastSensorLoop = now;
  } else if (now - _lastSensorLoop > _config.loopInterval) {
    uint16_t rawValue = analogRead(_config.inputPin);
    _lastReadValue = calculateAverageValue(rawValue);
    if (abs((int)_lastReadValue - (int)_previousReadValue) > _config.changeThreshold) {
      if (!_changing) {
        _lastChangeStartMillis = now;
      }
      _lastChangeMillis = now;
      _changing = true;
      _previousReadValue = _lastReadValue;
    }
    if (_changing && now - _lastChangeMillis > _config.minDebounceMs) {
      _value = _lastReadValue;
      _previousReadValue = _lastReadValue; // to reset current difference and prevent a 2nd small update
      _changing = false;
    } else if (_changing && now - _lastChangeStartMillis > _config.maxDebounceMs) {
      _value = _lastReadValue;
      _previousReadValue = _lastReadValue; // to reset current difference and prevent a 2nd small update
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
      Serial.printf("Photoresistor raw value: %d prev read value: %d last read value: %d value: %d sent value: %d\n",
                    rawValue, _previousReadValue, _lastReadValue, _value, _lastEventListenerValue);
    }
    _lastSensorLoop = now;
  }
}

uint16_t PhotoresistorModule::calculateAverageValue(uint16_t newValue) {
  sum -= samples[sampleIndex];
  samples[sampleIndex] = newValue;
  sum += newValue;
  sampleIndex = (sampleIndex + 1) % SAMPLE_COUNT;
  if (sampleIndex == 0) {
    filled = true;
  }

  int count = filled ? SAMPLE_COUNT : sampleIndex;
  return sum / count;
}
