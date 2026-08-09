#pragma once
#include <Arduino.h>
#include <WiFi.h>

class WifiModule {
public:
  enum class ConnectionResult {
    NOT_CONNECTED,
    CONNECTED
  };

  using ConnectionCallback = void (*)(ConnectionResult);

  WifiModule(const char* ssid, const char* password,
             unsigned long wifiLoopInterval);

  void connectToWifi();
  void loopWifi();
  void setConnectionCallback(ConnectionCallback connectionCallback);
  uint32_t getWifiErrorCount() const { return _wifiErrorCount; }
  bool isConnected() const { return _connected; }

private:
  const char* _ssid;
  const char* _password;
  uint8_t _bestBssid[6];
  unsigned long _wifiLoopInterval;
  unsigned long _lastWifiLoop = 0;
  uint32_t _wifiErrorCount = 0;
  ConnectionCallback _connectionCallback = nullptr;
  bool _connected = false;

  bool scanForBestBssid();
};
