#include "PhotoresistorModule.h"

PhotoresistorModule::PhotoresistorModule(const PhotoresistorConfig& config,
                                         AdcReader& adcReader,
                                         TimeProvider& timeProvider,
                                         Logger& logger)
    : _config(config)
    , _adcReader(adcReader)
    , _timeProvider(timeProvider)
    , _logger(logger)
{}

void PhotoresistorModule::loop() {
  unsigned long now = _timeProvider.millis();
  if (!_initialized) {
    _initialized = true;
    _baselineValue = _lastReadValue = _value = _adcReader.read(_config.inputPin);
    _lastChangeMillis = now;
    _lastEventListenerValue = _value;
    _lastEventListenerCallMillis = now;
    _lastSensorLoop = now;
  } else if (now - _lastSensorLoop > _config.loopInterval) {
    uint16_t rawValue = _adcReader.read(_config.inputPin);
    _lastReadValue = calculateAverageValue(rawValue);
    if (abs((int)_lastReadValue - (int)_baselineValue) > _config.changeThreshold) {
      if (!_changing) {
        _lastChangeStartMillis = now;
      }
      _lastChangeMillis = now;
      _changing = true;
      _baselineValue = _lastReadValue;
    }
    if (_changing && now - _lastChangeMillis > _config.minDebounceMs) {
      _value = _lastReadValue;
      _baselineValue = _lastReadValue; // to reset current difference and prevent a 2nd small update
      _changing = false;
    } else if (_changing && now - _lastChangeStartMillis > _config.maxDebounceMs) {
      _value = _lastReadValue;
      _baselineValue = _lastReadValue; // to reset current difference and prevent a 2nd small update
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
      _logger.printf("Photoresistor raw value: %d prev read value: %d last read value: %d value: %d sent value: %d\n",
                     rawValue, _baselineValue, _lastReadValue, _value, _lastEventListenerValue);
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
