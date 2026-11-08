#pragma once

#include <cmath>

#include "gpio/AdcReader.h"
#include "log/Logger.h"
#include "PhotoresistorConfig.h"
#include "PhotoresistorEventListener.h"
#include "time/TimeProvider.h"

class PhotoresistorModule {
public:
  PhotoresistorModule(const PhotoresistorConfig& config,
                      AdcReader& adcReader,
                      TimeProvider& timeProvider,
                      Logger& logger);
  void loop();
  void setEventListener(PhotoresistorEventListener* listener) {
    _eventListener = listener;
  }

  uint16_t getValue() const { return _value; }

private:
  PhotoresistorConfig _config;
  AdcReader& _adcReader;
  TimeProvider& _timeProvider;
  Logger& _logger;
  PhotoresistorEventListener* _eventListener = nullptr;
  unsigned long _lastSensorLoop = 0;

  static const int SAMPLE_COUNT = 5;
  uint16_t samples[SAMPLE_COUNT] = {0};
  int sampleIndex = 0;
  long sum = 0;
  bool filled = false;

  uint16_t _value = 65535;
  uint16_t _baselineValue = 65535;
  uint16_t _lastReadValue = 65535;
  bool _initialized = false;
  bool _changing = false;
  unsigned long _lastChangeStartMillis = 0;
  unsigned long _lastChangeMillis = 0;

  uint16_t _lastEventListenerValue = 65535;
  unsigned long _lastEventListenerCallMillis = 0;

  uint16_t calculateAverageValue(uint16_t newValue);
};