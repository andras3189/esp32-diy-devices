#include <Arduino.h>
#include <esp_system.h>
#include <esp_timer.h>

#include "GeneralTelemetryCollector.h"

GeneralTelemetryCollector::GeneralTelemetryCollector(const GeneralModule& generalModule)
    : _generalModule(generalModule) {}

void GeneralTelemetryCollector::getTelemetry(JsonDocument& doc) {
  int heapPercent = (ESP.getFreeHeap() * 100) / ESP.getHeapSize();
  float tempC = temperatureRead();

  doc["uptime"] = static_cast<uint64_t>(esp_timer_get_time() / 1000ULL);
  doc["freeheap_percent"] = heapPercent;
  doc["temp_internal"] = tempC;
  doc["slow_loops"] = _generalModule.getSlowLoopCount();
}
