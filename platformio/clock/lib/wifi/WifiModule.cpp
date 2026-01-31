#include "WifiModule.h"

WifiModule::WifiModule(const char* ssid, const char* password, unsigned long wifiLoopInterval)
    : _ssid(ssid), _password(password), _wifiLoopInterval(wifiLoopInterval) {}

void WifiModule::connectToWifi() {
  int failures = 0;
  bool firstLoop = true;
  _connected = false;
  wl_status_t previousWifiStatus = WL_DISCONNECTED;
  while (!_connected) {
    wl_status_t currentWifiStatus = WiFi.status();
    switch (currentWifiStatus) {
    case WL_NO_SHIELD:
    case WL_DISCONNECTED:
    case WL_STOPPED:
      if (firstLoop || (previousWifiStatus != WL_DISCONNECTED && previousWifiStatus != WL_NO_SHIELD && previousWifiStatus != WL_STOPPED)) {
        Serial.println("Connecting to WiFi");
        WiFi.mode(WIFI_MODE_STA);
        WiFi.begin(_ssid, _password);
        WiFi.setAutoReconnect(true);
        // disabling sleep will increase rssi but also device
        // temperature WiFi.setSleep(false);
      } else {
        delay(1000);
        failures++;
        if (failures % 60 == 0) {
          Serial.println("Restarting device");
          ESP.restart();
        }
      }
    case WL_IDLE_STATUS:
      delay(500);
      Serial.print(".");
      failures++;
      if (failures % 60 == 0) {
        Serial.println("Restarting device");
        ESP.restart();
      }
      break;
    case WL_CONNECTED:
      Serial.println("\nWiFi connected");
      Serial.print("IP address: ");
      Serial.println(WiFi.localIP());
      _connected = true;
      if (_connectionCallback) {
        _connectionCallback(ConnectionResult::CONNECTED);
      }
      break;
    case WL_CONNECT_FAILED:
      delay(900);
      Serial.println("\nConnection failed");
      WiFi.disconnect();
      delay(100);
      failures++;
      if (failures % 10 == 0) {
        delay(4000);
      }
      if (failures % 60 == 0) {
        Serial.println("Restarting device");
        ESP.restart();
      }
      break;
    case WL_CONNECTION_LOST:
      delay(900);
      Serial.println("Connection lost");
      WiFi.disconnect();
      delay(100);
      failures++;
      if (failures % 10 == 0) {
        delay(5000);
        Serial.println("Restarting device");
        ESP.restart();
      }
      break;
    case WL_NO_SSID_AVAIL:
      delay(5000);
      Serial.println("No SSID available");
      WiFi.disconnect();
      delay(100);
      failures++;
      if (failures % 10 == 0) {
        delay(15000);
      }
      if (failures % 100 == 0) {
        Serial.println("Restarting device");
        ESP.restart();
      }
      break;
    default:
      Serial.printf("\nUnhandled wifi status: %d\n", WiFi.status());
      delay(5000);
      Serial.println("Restarting device");
      ESP.restart();
      break;
    }
    firstLoop = false;
    previousWifiStatus = currentWifiStatus;
  }
}

void WifiModule::loopWifi() {
  if (millis() - _lastWifiLoop > _wifiLoopInterval) {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.printf("Wifi connection failed with state %d\n",
                    WiFi.status());
      _wifiErrorCount++;
      _connected = false;
      if (_connectionCallback) {
        _connectionCallback(ConnectionResult::NOT_CONNECTED);
      }
      connectToWifi();
    }
    _lastWifiLoop = millis();
  }
}

void WifiModule::setConnectionCallback(ConnectionCallback connectionCallback) {
  _connectionCallback = connectionCallback;
}
