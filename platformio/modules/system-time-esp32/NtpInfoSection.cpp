#include "NtpInfoSection.h"

#include <Arduino.h>
#include <IPAddress.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace {

double normalizeZeroMs(double valueMs) {
  return (valueMs > -0.005 && valueMs < 0.005) ? 0.0 : valueMs;
}

} // namespace

NtpInfoSection::NtpInfoSection(const SystemTimeModule& systemTimeModule) : _systemTimeModule(systemTimeModule) {}

void NtpInfoSection::renderHtml(httpd_req_t* req, Language lang) {
  char buf[128];

  sendSectionHeader(req, Messages::ntpInfoHeader(lang));

  bool isHighPrecision = _systemTimeModule.getSyncMode() == NtpSyncMode::HIGH_PRECISION;
  sendRow(req,
          Messages::ntpSyncModeLabel(lang),
          isHighPrecision ? Messages::ntpSyncModeHighPrecision(lang) : Messages::ntpSyncModeBuiltin(lang));

  if (_systemTimeModule.hasLastSuccessSync()) {
    time_t lastSyncSec = static_cast<time_t>(_systemTimeModule.getLastSuccessSyncUs() / 1000000LL);
    struct tm timeinfo;
    localtime_r(&lastSyncSec, &timeinfo);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeinfo);
    sendRow(req, Messages::ntpLastSyncLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpLastSyncLabel(lang), "N/A");
  }

  unsigned long nextSyncMs = 0;
  if (_systemTimeModule.isSyncInProgress()) {
    sendRow(req, Messages::ntpNextSyncLabel(lang), Messages::ntpSyncInProgressText(lang));
  } else if (_systemTimeModule.getNextSyncInMs(nextSyncMs)) {
    formatCountdown(buf, sizeof(buf), nextSyncMs);
    sendRow(req, Messages::ntpNextSyncLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpNextSyncLabel(lang), "N/A");
  }

  if (isHighPrecision) {
    if (_systemTimeModule.hasLastSyncServer()) {
      IPAddress ip(_systemTimeModule.getLastSyncServerIp());
      char ipBuf[16];
      snprintf(ipBuf, sizeof(ipBuf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
      const char* host = _systemTimeModule.getLastSyncServerHost();
      if (host != nullptr && host[0] != '\0' && strcmp(host, ipBuf) != 0) {
        snprintf(buf, sizeof(buf), "%s (%s)", ipBuf, host);
      } else {
        snprintf(buf, sizeof(buf), "%s", ipBuf);
      }
      sendRow(req, Messages::ntpServerLabel(lang), buf);
    } else {
      sendRow(req, Messages::ntpServerLabel(lang), "N/A");
    }

    if (_systemTimeModule.hasLastSyncRtt()) {
      double rttMs = normalizeZeroMs(_systemTimeModule.getLastSyncRttUs() / 1000.0);
      snprintf(buf, sizeof(buf), "%.2f ms", rttMs);
      sendRow(req, Messages::ntpRttLabel(lang), buf);
    } else {
      sendRow(req, Messages::ntpRttLabel(lang), "N/A");
    }

    if (_systemTimeModule.hasLastSyncOffset()) {
      double offsetMs = normalizeZeroMs(_systemTimeModule.getLastSyncOffsetUs() / 1000.0);
      snprintf(buf, sizeof(buf), "%.2f ms", offsetMs);
      sendRow(req, Messages::ntpOffsetLabel(lang), buf);
    } else {
      sendRow(req, Messages::ntpOffsetLabel(lang), "N/A");
    }
  }
}

void NtpInfoSection::formatCountdown(char* out, size_t outSize, unsigned long remainingMs) {
  unsigned long totalSec = (remainingMs + 999UL) / 1000UL;
  unsigned long hours = totalSec / 3600UL;
  unsigned long mins = (totalSec % 3600UL) / 60UL;
  unsigned long secs = totalSec % 60UL;

  if (hours > 0) {
    snprintf(out, outSize, "%luh %02lum %02lus", hours, mins, secs);
  } else if (mins > 0) {
    snprintf(out, outSize, "%lum %02lus", mins, secs);
  } else {
    snprintf(out, outSize, "%lus", secs);
  }
}
