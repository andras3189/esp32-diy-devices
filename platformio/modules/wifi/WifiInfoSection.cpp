#include "WifiInfoSection.h"
#include <cinttypes>

#include <Arduino.h>
#include <WiFi.h>

void WifiInfoSection::renderHtml(httpd_req_t* req, Language lang) {
  char buf[128];

  sendSectionHeader(req, Messages::wifiInfoHeader(lang));

  wifi_mode_t mode = WiFi.getMode();
  const char* modeText = (mode == WIFI_STA)    ? "STA (Station)" :
                         (mode == WIFI_AP)     ? "AP (Access Point)" :
                         (mode == WIFI_AP_STA) ? "AP + STA" :
                                                 "OFF";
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

      snprintf(buf, sizeof(buf), "%" PRId32, WiFi.channel());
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

void WifiInfoSection::formatIp(char* out, size_t outSize, const IPAddress& ip) {
  snprintf(out, outSize, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
}
