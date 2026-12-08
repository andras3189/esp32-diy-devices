#include "Sht40Module.h"

#include <Wire.h>

Sht40Module::Sht40Module(const Sht40Config& config, Logger& logger) : _config(config), _logger(logger) {}

void Sht40Module::setup() {
  Wire.begin(_config.sdaPin, _config.sclPin);

  if (!_initialized) {
    initialize();
  }
}

void Sht40Module::loop() {
  unsigned long now = millis();
  if (now - _lastSensorLoop > _config.loopInterval) {
    if (!_initialized) {
      initialize();
    } else {
      sensors_event_t humiditySHT, temperatureSHT;
      if (_sht4.getEvent(&humiditySHT, &temperatureSHT)) {
        _temperature = temperatureSHT.temperature;
        _humidity = humiditySHT.relative_humidity;

        if (_config.printToSerial) {
          printToSerial();
        }

      } else {
        _logger.warn("SHT40 read failed\n");
        _errorCount++;
      }
    }
    _lastSensorLoop = now;
  }
}

void Sht40Module::initialize() {
  if (!_sht4.begin()) {
    _logger.warn("SHT40 not found\n");
  } else {
    _sht4.setPrecision(SHT4X_HIGH_PRECISION);
    _sht4.setHeater(SHT4X_NO_HEATER);
    _initialized = true;
  }
}

void Sht40Module::printToSerial() {
  _logger.debug("SHT40 temperature: %.2f °C, humidity: %.2f %%\n", _temperature, _humidity);
}
