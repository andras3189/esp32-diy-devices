#include <Arduino.h>
#include <esp_system.h>

#include "GeneralTelemetryCollector.h"

void GeneralTelemetryCollector::getTelemetry(JsonDocument& doc) {
  int heapPercent = (ESP.getFreeHeap() * 100) / ESP.getHeapSize();
  float tempC = temperatureRead();

  doc["uptime"] = millis();
  doc["freeheap_percent"] = heapPercent;
  doc["temp_internal"] = tempC;
}
