#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <DNSServer.h>

#include "WifiConfig.h"
#include "log/Logger.h"

class WifiModule {
public:
  enum class ConnectionResult {
    NOT_CONNECTED,
    CONNECTED
  };

  using ConnectionCallback = void (*)(ConnectionResult);

  WifiModule(unsigned long wifiLoopInterval, Logger& logger);

  void setup(bool forceAPMode);
  void loop();
  void setConnectionCallback(ConnectionCallback connectionCallback);
  uint32_t getWifiErrorCount() const { return _wifiErrorCount; }
  bool isConnected() const { return _connected; }
  bool isAPMode() const { return _apMode; }

private:
  char _ssid[33];
  char _password[65];
  uint8_t _bestBssid[6];
  unsigned long _wifiLoopInterval;
  Logger& _logger;
  unsigned long _lastWifiLoop = 0;
  unsigned long _lastConnectAttempt = 0;
  uint32_t _wifiErrorCount = 0;
  ConnectionCallback _connectionCallback = nullptr;
  bool _connected = false;
  bool _apMode = false;
  bool _sleep = WIFI_SLEEP_DEFAULT;
  Preferences _preferences;
  DNSServer _dnsServer;

  void startAP();
  void connectToWifi();
  void loopWifi();
  bool scanForBestBssid();
};
