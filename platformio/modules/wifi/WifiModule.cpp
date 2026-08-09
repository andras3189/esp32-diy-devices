#include "WifiModule.h"

WifiModule::WifiModule(unsigned long wifiLoopInterval) : _wifiLoopInterval(wifiLoopInterval) {}

void WifiModule::setup(bool forceAPMode) {
  _preferences.begin("wifi", true);
  memset(_ssid, 0, sizeof(_ssid));
  memset(_password, 0, sizeof(_password));
  size_t bytesRead = _preferences.getBytes("ssid", _ssid, sizeof(_ssid) - 1);
  _preferences.getBytes("pw", _password, sizeof(_password) - 1);
  _preferences.end();

  _apMode = bytesRead <= 0 || forceAPMode;

  if (_apMode) {
    startAP();
  } else {
    connectToWifi();
  }
}

void WifiModule::startAP() {
  WiFi.mode(WIFI_AP);
  char apSSID[32];
  snprintf(apSSID, sizeof(apSSID), "ESP32_AP_%02d", ESP_ID);
  WiFi.softAP(apSSID);

  _dnsServer.start(53, "*", WiFi.softAPIP());
}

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
        if (scanForBestBssid()) {
          WiFi.begin(_ssid, _password, 0, _bestBssid);
        } else {
          WiFi.begin(_ssid, _password);
        }

        WiFi.setAutoReconnect(true);
        // disabling sleep will increase rssi but also device temperature
        // WiFi.setSleep(false);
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

void WifiModule::loop() {
  if (_apMode) {
    _dnsServer.processNextRequest();
  } else {
    loopWifi();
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

bool WifiModule::scanForBestBssid() {
  Serial.println("Scanning wifi networks...");

  int n = WiFi.scanNetworks(false, true, false, 300, 0, _ssid);
  Serial.println("Wifi scan finished");

  int bestRssi = -100;
  bool found = false;

  if (n <= 0) {
    Serial.println("No networks found.");
    return false;
  } else {
    Serial.printf("%i networks found:\n", n);
    for (int i = 0; i < n; ++i) {
      Serial.print(i);
      Serial.print(": ");
      Serial.print(WiFi.SSID(i));
      Serial.print(" (");
      Serial.print(WiFi.RSSI(i));
      Serial.print(")");
      Serial.print(" BSSID:");
      Serial.print(WiFi.BSSIDstr(i).c_str());
      Serial.println((WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? " " : "*");
      delay(10);
    }
    Serial.println("");
  }

  for (int i = 0; i < n; ++i) {
    int currentRssi = WiFi.RSSI(i);

    if (currentRssi > bestRssi) {
      bestRssi = currentRssi;

      uint8_t* bssidPtr = WiFi.BSSID(i);
      memcpy(_bestBssid, bssidPtr, 6);

      found = true;
    }
  }

  WiFi.scanDelete();

  if (found) {
    Serial.print("Best BSSID: ");
    for (int i = 0; i < 6; i++) {
      if (_bestBssid[i] < 0x10) {
        Serial.print("0");
      }
      Serial.print(_bestBssid[i], HEX);
      if (i < 5) {
        Serial.print(":");
      }
    }
    Serial.println();
  }
  return found;
}
