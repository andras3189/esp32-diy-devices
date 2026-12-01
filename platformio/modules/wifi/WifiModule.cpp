#include "WifiModule.h"

WifiModule::WifiModule(unsigned long wifiLoopInterval) : _wifiLoopInterval(wifiLoopInterval) {}

void WifiModule::setup(bool forceAPMode) {
  _preferences.begin("wifi", true);
  memset(_ssid, 0, sizeof(_ssid));
  memset(_password, 0, sizeof(_password));
  size_t bytesRead = _preferences.getBytes("ssid", _ssid, sizeof(_ssid) - 1);
  _preferences.getBytes("pw", _password, sizeof(_password) - 1);
  _sleep = _preferences.getBool("sleep", WIFI_SLEEP_DEFAULT);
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

  uint64_t chipId = ESP.getEfuseMac();
  uint16_t uniqueId = (uint16_t)(chipId >> 32); 

  char apSSID[32];
  snprintf(apSSID, sizeof(apSSID), "ESP32_AP_%04X", uniqueId);
  WiFi.softAP(apSSID);

  _dnsServer.start(53, "*", WiFi.softAPIP());
}

void WifiModule::connectToWifi() {

  Serial.println("Connecting to WiFi");
  WiFi.mode(WIFI_MODE_STA);
  WiFi.setSleep(_sleep);
  Serial.printf("WiFi sleep: %s\n", _sleep ? "enabled" : "disabled");
  if (scanForBestBssid()) {
    WiFi.begin(_ssid, _password, 0, _bestBssid);
  } else {
    WiFi.begin(_ssid, _password);
  }

  WiFi.setAutoReconnect(true);
  _connected = false;
  _lastConnectAttempt = millis();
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
    wl_status_t status = WiFi.status();

    if (status == WL_CONNECTED) {
      if (!_connected) {
        Serial.println("WiFi connected");
        Serial.print("IP address: ");
        Serial.println(WiFi.localIP());
        _connected = true;
        if (_connectionCallback) {
          _connectionCallback(ConnectionResult::CONNECTED);
        }
      }
    } else {
      if (_connected) {
        Serial.printf("Wifi connection failed with state %d\n", status);
        _wifiErrorCount++;
        _connected = false;
        if (_connectionCallback) {
          _connectionCallback(ConnectionResult::NOT_CONNECTED);
        }
      }

      // WL_IDLE_STATUS (connecting in progress) -> 60s timeout, otherwise 30s
      unsigned long timeout = (status == WL_IDLE_STATUS) ? 60000 : 30000;

      if (millis() - _lastConnectAttempt > timeout) {
        Serial.printf("Reconnecting to WiFi (status: %d)...\n", status);
        WiFi.disconnect();
        connectToWifi();
      }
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
      uint8_t* bssidPtr = WiFi.BSSID(i);
      if (bssidPtr != nullptr) {
        bestRssi = currentRssi;
        memcpy(_bestBssid, bssidPtr, 6);
        found = true;
      }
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
