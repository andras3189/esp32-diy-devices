#include "SystemInfoSection.h"
#include <cinttypes>

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <time.h>

void SystemInfoSection::renderHtml(httpd_req_t* req, Language lang) {
  char buf[128];

  // 1. System & CPU
  sendSectionHeader(req, Messages::systemCpuHeader(lang));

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
    snprintf(buf, sizeof(buf), "%.1f °C", chipTemp);
    sendRow(req, Messages::chipTempLabel(lang), buf);
  }

  snprintf(buf, sizeof(buf), "%" PRIu32 " MHz", ESP.getCpuFreqMHz());
  sendRow(req, Messages::cpuFreqLabel(lang), buf);

  sendRow(req, Messages::sdkVersionLabel(lang), ESP.getSdkVersion());
#ifdef FIRMWARE_VERSION
  sendRow(req, Messages::firmwareVersionLabel(lang), FIRMWARE_VERSION);
#endif

  // Uptime
  uint64_t sec = esp_timer_get_time() / 1000000ULL;
  unsigned days = sec / 86400ULL;
  sec %= 86400ULL;
  unsigned hours = sec / 3600ULL;
  sec %= 3600ULL;
  unsigned mins = sec / 60ULL;
  unsigned secs = sec % 60ULL;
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
  snprintf(buf, sizeof(buf), "%" PRIu32, ESP.getCycleCount());
  sendRow(req, Messages::cycleCountLabel(lang), buf);

  // 2. Memory (SRAM / Heap)
  sendSectionHeader(req, Messages::memoryHeader(lang));

  snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f KB)", ESP.getHeapSize(), ESP.getHeapSize() / 1024.0);
  sendRow(req, Messages::totalHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f KB)", ESP.getFreeHeap(), ESP.getFreeHeap() / 1024.0);
  sendRow(req, Messages::freeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f KB)", ESP.getMinFreeHeap(), ESP.getMinFreeHeap() / 1024.0);
  sendRow(req, Messages::minFreeHeapLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f KB)", ESP.getMaxAllocHeap(), ESP.getMaxAllocHeap() / 1024.0);
  sendRow(req, Messages::maxAllocHeapLabel(lang), buf);

  // 3. PSRAM
  sendSectionHeader(req, Messages::psramHeader(lang));

  if (psramFound()) {
    sendRow(req, Messages::psramStatusLabel(lang), Messages::presentText(lang));

    snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f MB)", ESP.getPsramSize(), ESP.getPsramSize() / (1024.0 * 1024.0));
    sendRow(req, Messages::totalPsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f MB)", ESP.getFreePsram(), ESP.getFreePsram() / (1024.0 * 1024.0));
    sendRow(req, Messages::freePsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f MB)", ESP.getMinFreePsram(), ESP.getMinFreePsram() / (1024.0 * 1024.0));
    sendRow(req, Messages::minFreePsramLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f MB)", ESP.getMaxAllocPsram(), ESP.getMaxAllocPsram() / (1024.0 * 1024.0));
    sendRow(req, Messages::maxAllocPsramLabel(lang), buf);
  } else {
    sendRow(req, Messages::psramStatusLabel(lang), Messages::notPresentText(lang));
  }

  // 4. Flash & Filesystem
  sendSectionHeader(req, Messages::flashFilesystemHeader(lang));

  snprintf(buf, sizeof(buf), "%.2f MB", ESP.getFlashChipSize() / (1024.0 * 1024.0));
  sendRow(req, Messages::flashSizeLabel(lang), buf);

  const char* modeStr = (ESP.getFlashChipMode() == FM_QIO)  ? "QIO" :
                        (ESP.getFlashChipMode() == FM_QOUT) ? "QOUT" :
                        (ESP.getFlashChipMode() == FM_DIO)  ? "DIO" :
                        (ESP.getFlashChipMode() == FM_DOUT) ? "DOUT" :
                                                              "UNKNOWN";
  snprintf(buf, sizeof(buf), "%" PRIu32 " MHz (%s)", ESP.getFlashChipSpeed() / 1000000, modeStr);
  sendRow(req, Messages::flashSpeedLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f KB)", ESP.getSketchSize(), ESP.getSketchSize() / 1024.0);
  sendRow(req, Messages::sketchSizeLabel(lang), buf);

  snprintf(buf, sizeof(buf), "%" PRIu32 " B (%.1f KB)", ESP.getFreeSketchSpace(), ESP.getFreeSketchSpace() / 1024.0);
  sendRow(req, Messages::freeSketchSpaceLabel(lang), buf);

  sendRow(req, Messages::sketchMd5Label(lang), ESP.getSketchMD5().c_str());

  if (LittleFS.begin(true)) {
    size_t totalSpiffs = LittleFS.totalBytes();
    size_t usedSpiffs = LittleFS.usedBytes();
    size_t freeSpiffs = (totalSpiffs > usedSpiffs) ? (totalSpiffs - usedSpiffs) : 0;
    float usedPct = (totalSpiffs > 0) ? (usedSpiffs * 100.0 / totalSpiffs) : 0.0;

    snprintf(buf, sizeof(buf), "%zu B (%.1f KB)", totalSpiffs, totalSpiffs / 1024.0);
    sendRow(req, Messages::spiffsTotalLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%zu B (%.1f%%)", usedSpiffs, usedPct);
    sendRow(req, Messages::spiffsUsedLabel(lang), buf);

    snprintf(buf, sizeof(buf), "%zu B (%.1f KB)", freeSpiffs, freeSpiffs / 1024.0);
    sendRow(req, Messages::spiffsFreeLabel(lang), buf);
  }
}
