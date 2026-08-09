#include "Sht40StatusCollector.h"

Sht40StatusCollector::Sht40StatusCollector(Sht40Module& sht40Module) : _sht40Module(sht40Module) {
}

void Sht40StatusCollector::getStatus(JsonDocument& doc) {
  if (!isnan(_sht40Module.getTemperature())) {
    doc["sht40"]["temperature"] = _sht40Module.getTemperature();
  } else {
    doc["sht40"]["temperature"] = NAN;
  }

  if (!isnan(_sht40Module.getHumidity())) {
    doc["sht40"]["humidity"] = _sht40Module.getHumidity();
  } else {
    doc["sht40"]["humidity"] = NAN;
  }
}
