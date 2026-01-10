#include "Sht40Module.h"

#include <Wire.h>

Sht40Module::Sht40Module(const Sht40Config& config) : _config(config) {
}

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
        Serial.println("SHT40 read failed");
        _errorCount++;
      }
    }
    _lastSensorLoop = now;
  }
}

void Sht40Module::initialize() {
  if (!_sht4.begin()) {
    Serial.println("SHT40 not found");
  } else {
    _sht4.setPrecision(SHT4X_HIGH_PRECISION);
    _sht4.setHeater(SHT4X_NO_HEATER);
    _initialized = true;
  }
}

void Sht40Module::printToSerial() {
  Serial.print("SHT40 Temperature: ");
  Serial.print(_temperature);
  Serial.println(" °C");

  Serial.print("SHT40 Humidity: ");
  Serial.print(_humidity);
  Serial.println(" %");
}
