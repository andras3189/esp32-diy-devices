#include "DeviceInfoPage.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <time.h>

void DeviceInfoPage::render(httpd_req_t* req, Language lang) {
  char buf[128];

  // 1. System & CPU
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::systemCpuHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  char deviceNameInfo[65] = "";
  Preferences preferences;
  preferences.begin("sys", true);
  size_t devNameReadInfo = preferences.getBytes("name", deviceNameInfo, sizeof(deviceNameInfo) - 1);
  preferences.end();
  if (devNameReadInfo > 0) {
    deviceNameInfo[devNameReadInfo] = '\0';
  } else {
    deviceNameInfo[0] = '\0';
  }

  sendRow(req, Messages::deviceNameLabel(lang), deviceNameInfo[0] != '\0' ? deviceNameInfo : "N/A");
#ifdef DEVICE_MODEL
  sendRow(req, Messages::deviceModelLabel(lang), DEVICE_MODEL);
#endif

  snprintf(buf, sizeof(buf), "%s r%u (%uc)", ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores());
  sendRow(req, Messages::chipModelLabel(lang), buf);

  float chipTemp = temperatureRead();
  if (isnan(chipTemp) || chipTemp < -40.0f || chipTemp > 150.0f) {
    sendRow(req, Messages::chipTempLabel(lang), "N/A");
  } else {
    snprintf(buf, sizeof(buf), "%.1f &deg;C", chipTemp);
    sendRow(req, Messages::chipTempLabel(lang), buf);
  }

  snprintf(buf, sizeof(buf), "%u MHz", ESP.getCpuFreqMHz());
  sendRow(req, Messages::cpuFreqLabel(lang), buf);

  sendRow(req, Messages::sdkVersionLabel(lang), ESP.getSdkVersion());
#ifdef FIRMWARE_VERSION
  sendRow(req, Messages::firmwareVersionLabel(lang), FIRMWARE_VERSION);
#endif

  // Uptime
  uint64_t sec = esp_timer_get_time() / 1000000ULL;
  uint32_t days = sec / 86400ULL;
  sec %= 86400ULL;
  uint32_t hours = sec / 3600ULL;
  sec %= 3600ULL;
  uint32_t mins = sec / 60ULL;
  uint32_t secs = sec % 60ULL;
  if (days > 0) {
    snprintf(buf, sizeof(buf), "%ud %02uh %02um %02us", days, hours, mins, secs);
  } else {
    snprintf(buf, sizeof(buf), "%02uh %02um %02us", hours, mins, secs);
  }
  sendRow(req, Messages::uptimeLabel(lang), buf);

  // System Time (if NTP synchronized)
  time_t now = time(nullptr);
  if (now > 1600000000) {
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    char timeBuf[64];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &timeinfo);
    sendRow(req, Messages::systemTimeLabel(lang), timeBuf);
  }

  // Reset reason
  esp_reset_reason_t resetReason = esp_reset_reason();
  sendRow(req, Messages::resetReasonLabel(lang), Messages::resetReasonText(resetReason, lang));

  // Cycle count
  snprintf(buf, sizeof(buf), "%u", ESP.getCycleCount());
  sendRow(req, Messages::cycleCountLabel(lang), buf);

  // 2. Memory (SRAM / Heap)
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::memoryHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getHeapSize(), ESP.getHeapSize() / 1024.0);
  sendRow(req, Messages::totalHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getFreeHeap(), ESP.getFreeHeap() / 1024.0);
  sendRow(req, Messages::freeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getMinFreeHeap(), ESP.getMinFreeHeap() / 1024.0);
  sendRow(req, Messages::minFreeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getMaxAllocHeap(), ESP.getMaxAllocHeap() / 1024.0);
  sendRow(req, Messages::maxAllocHeapLabel(lang), buf);

  // 3. PSRAM
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::psramHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  if (psramFound()) {
    sendRow(req, Messages::psramStatusLabel(lang), Messages::presentText(lang));

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getPsramSize(), ESP.getPsramSize() / (1024.0 * 1024.0));
    sendRow(req, Messages::totalPsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getFreePsram(), ESP.getFreePsram() / (1024.0 * 1024.0));
    sendRow(req, Messages::freePsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getMinFreePsram(), ESP.getMinFreePsram() / (1024.0 * 1024.0));
    sendRow(req, Messages::minFreePsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f MB)", ESP.getMaxAllocPsram(), ESP.getMaxAllocPsram() / (1024.0 * 1024.0));
    sendRow(req, Messages::maxAllocPsramLabel(lang), buf);
  } else {
    sendRow(req, Messages::psramStatusLabel(lang), Messages::notPresentText(lang));
  }

  // 4. Flash & Filesystem
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::flashFilesystemHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  snprintf(buf, sizeof(buf), "%.2f MB", ESP.getFlashChipSize() / (1024.0 * 1024.0));
  sendRow(req, Messages::flashSizeLabel(lang), buf);

  const char* modeStr = (ESP.getFlashChipMode() == FM_QIO) ? "QIO" :
                        (ESP.getFlashChipMode() == FM_QOUT) ? "QOUT" :
                        (ESP.getFlashChipMode() == FM_DIO) ? "DIO" :
                        (ESP.getFlashChipMode() == FM_DOUT) ? "DOUT" : "UNKNOWN";
  snprintf(buf, sizeof(buf), "%u MHz (%s)", ESP.getFlashChipSpeed() / 1000000, modeStr);
  sendRow(req, Messages::flashSpeedLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getSketchSize(), ESP.getSketchSize() / 1024.0);
  sendRow(req, Messages::sketchSizeLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%u B (%.1f KB)", ESP.getFreeSketchSpace(), ESP.getFreeSketchSpace() / 1024.0);
  sendRow(req, Messages::freeSketchSpaceLabel(lang), buf);

  sendRow(req, Messages::sketchMd5Label(lang), ESP.getSketchMD5().c_str());

  if (LittleFS.begin(true)) {
    size_t totalSpiffs = LittleFS.totalBytes();
    size_t usedSpiffs = LittleFS.usedBytes();
    size_t freeSpiffs = (totalSpiffs > usedSpiffs) ? (totalSpiffs - usedSpiffs) : 0;
    float usedPct = (totalSpiffs > 0) ? (usedSpiffs * 100.0 / totalSpiffs) : 0.0;

    snprintf(buf, sizeof(buf), "%u B (%.1f KB)", totalSpiffs, totalSpiffs / 1024.0);
    sendRow(req, Messages::spiffsTotalLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f%%)", usedSpiffs, usedPct);
    sendRow(req, Messages::spiffsUsedLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%u B (%.1f KB)", freeSpiffs, freeSpiffs / 1024.0);
    sendRow(req, Messages::spiffsFreeLabel(lang), buf);
  }

  // 5. Wi-Fi Information
  sendChunk(req, R"rawhtml(<h3>)rawhtml");
  sendChunk(req, Messages::wifiInfoHeader(lang));
  sendChunk(req, R"rawhtml(</h3>)rawhtml");

  wifi_mode_t mode = WiFi.getMode();
  const char* modeText = (mode == WIFI_STA) ? "STA (Station)" :
                         (mode == WIFI_AP) ? "AP (Access Point)" :
                         (mode == WIFI_AP_STA) ? "AP + STA" : "OFF";
  sendRow(req, Messages::wifiModeLabel(lang), modeText);

  if (mode == WIFI_STA || mode == WIFI_AP_STA) {
    bool connected = (WiFi.status() == WL_CONNECTED);
    sendRow(req, Messages::wifiStatusLabel(lang), connected ? "Connected" : "Disconnected");

    if (connected) {
      sendRow(req, Messages::wifiSsidLabel(lang), WiFi.SSID().c_str());

      int rssi = WiFi.RSSI();
      int quality = 0;
      if (rssi <= -100) {
        quality = 0;
      } else if (rssi >= -50) {
        quality = 100;
      } else {
        quality = 2 * (rssi + 100);
      }

      snprintf(buf, sizeof(buf), "%d dBm (%d%%)", rssi, quality);
      sendRow(req, Messages::rssiLabel(lang), buf);

      formatIp(buf, sizeof(buf), WiFi.localIP());
      sendRow(req, Messages::ipAddressLabel(lang), buf);
      formatIp(buf, sizeof(buf), WiFi.subnetMask());
      sendRow(req, Messages::subnetMaskLabel(lang), buf);
      formatIp(buf, sizeof(buf), WiFi.gatewayIP());
      sendRow(req, Messages::gatewayLabel(lang), buf);

      IPAddress dns1 = WiFi.dnsIP(0);
      if (dns1 != INADDR_NONE && dns1 != IPAddress(0, 0, 0, 0)) {
        formatIp(buf, sizeof(buf), dns1);
        sendRow(req, Messages::dns1Label(lang), buf);
      }
      IPAddress dns2 = WiFi.dnsIP(1);
      if (dns2 != INADDR_NONE && dns2 != IPAddress(0, 0, 0, 0)) {
        formatIp(buf, sizeof(buf), dns2);
        sendRow(req, Messages::dns2Label(lang), buf);
      }

      sendRow(req, Messages::macAddressLabel(lang), WiFi.macAddress().c_str());
      sendRow(req, Messages::bssidLabel(lang), WiFi.BSSIDstr().c_str());

      snprintf(buf, sizeof(buf), "%d", WiFi.channel());
      sendRow(req, Messages::channelLabel(lang), buf);

      sendRow(req, Messages::hostnameLabel(lang), WiFi.getHostname());
    }
  }

  if (mode == WIFI_AP || mode == WIFI_AP_STA) {
    sendRow(req, Messages::wifiSsidLabel(lang), WiFi.softAPSSID().c_str());
    formatIp(buf, sizeof(buf), WiFi.softAPIP());
    sendRow(req, Messages::ipAddressLabel(lang), buf);
    sendRow(req, Messages::macAddressLabel(lang), WiFi.softAPmacAddress().c_str());

    snprintf(buf, sizeof(buf), "%u", WiFi.softAPgetStationNum());
    sendRow(req, Messages::connectedClientsLabel(lang), buf);
  }
}

void DeviceInfoPage::sendChunk(httpd_req_t* req, const char* str) {
  if (str != nullptr && str[0] != '\0') {
    httpd_resp_sendstr_chunk(req, str);
  }
}

void DeviceInfoPage::sendRow(httpd_req_t* req, const char* label, const char* val) {
  sendChunk(req, R"rawhtml(<div class="info-row"><span class="info-label">)rawhtml");
  sendChunk(req, label);
  sendChunk(req, R"rawhtml(</span><span class="info-val">)rawhtml");
  sendChunk(req, val);
  sendChunk(req, R"rawhtml(</span></div>)rawhtml");
}

void DeviceInfoPage::formatIp(char* out, size_t outSize, const IPAddress& ip) {
  snprintf(out, outSize, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
}
