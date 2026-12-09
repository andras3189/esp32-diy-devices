#include "WifiModule.h"

WifiModule::WifiModule(unsigned long wifiLoopInterval, Logger& logger)
    : _wifiLoopInterval(wifiLoopInterval), _logger(logger) {}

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
  _logger.info("Connecting to WiFi, sleep %s", _sleep ? "enabled" : "disabled");
  WiFi.mode(WIFI_MODE_STA);
  WiFi.setSleep(_sleep);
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
        IPAddress ip = WiFi.localIP();
        _logger.info("WiFi connected, IP address: %u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        _connected = true;
        if (_connectionCallback) {
          _connectionCallback(ConnectionResult::CONNECTED);
        }
      }
    } else {
      if (_connected) {
        _logger.warn("WiFi connection lost, status: %d", status);
        _wifiErrorCount++;
        _connected = false;
        if (_connectionCallback) {
          _connectionCallback(ConnectionResult::NOT_CONNECTED);
        }
      }

      // WL_IDLE_STATUS (connecting in progress) -> 60s timeout, otherwise 30s
      unsigned long timeout = (status == WL_IDLE_STATUS) ? 60000 : 30000;

      if (millis() - _lastConnectAttempt > timeout) {
        _logger.info("Reconnecting to WiFi, status: %d", status);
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
  int n = WiFi.scanNetworks(false, true, false, 300, 0, _ssid);

  int bestRssi = -100;
  bool found = false;

  if (n <= 0) {
    _logger.warn("WiFi scan: no networks found");
    return false;
  } else {
    _logger.info("WiFi scan: %d networks found", n);
    for (int i = 0; i < n; ++i) {
      _logger.debug("  %d: %s (%d) BSSID: %s%s", i, WiFi.SSID(i).c_str(), static_cast<int>(WiFi.RSSI(i)), WiFi.BSSIDstr(i).c_str(),
                    (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "" : " *");
    }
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
    _logger.info("Best BSSID: %02X:%02X:%02X:%02X:%02X:%02X", _bestBssid[0], _bestBssid[1], _bestBssid[2],
                 _bestBssid[3], _bestBssid[4], _bestBssid[5]);
  }
  return found;
}
