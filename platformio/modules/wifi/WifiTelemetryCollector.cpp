#include "WifiTelemetryCollector.h"

WifiTelemetryCollector::WifiTelemetryCollector(WifiModule& wifiModule) : _wifiModule(wifiModule) {}

void WifiTelemetryCollector::getTelemetry(JsonDocument& doc) {
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["wifi_errors"] = _wifiModule.getWifiErrorCount();
}
