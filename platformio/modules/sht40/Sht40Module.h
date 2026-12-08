#pragma once

#include <Adafruit_SHT4x.h>

#include "Sht40Config.h"
#include "log/Logger.h"

class Sht40Module {
public:
  Sht40Module(const Sht40Config& config, Logger& logger);
  void setup();
  void loop();

  float getTemperature() const { return _temperature; }
  float getHumidity() const { return _humidity; }
  uint32_t getErrorCount() const { return _errorCount; }

private:
  Sht40Config _config;
  Logger& _logger;
  unsigned long _lastSensorLoop = 0;

  bool _initialized = false;
  float _temperature = NAN;
  float _humidity = NAN;

  uint32_t _errorCount = 0;
  Adafruit_SHT4x _sht4;

  void initialize();
  void printToSerial();
};
