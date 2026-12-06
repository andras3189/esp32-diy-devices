#include "HighPrecisionTimeInfoSection.h"

#include <stdio.h>
#include <string.h>

#include "http/InfoFormat.h"

HighPrecisionTimeInfoSection::HighPrecisionTimeInfoSection(const HighPrecisionTimeModule& highPrecisionTimeModule)
    : _highPrecisionTimeModule(highPrecisionTimeModule) {}

void HighPrecisionTimeInfoSection::renderHtml(httpd_req_t* req, Language lang) {
  char buf[128];

  sendSectionHeader(req, Messages::hpSyncInfoHeader(lang));

  if (!_highPrecisionTimeModule.isRunning()) {
    sendRow(req, Messages::hpSyncStatusLabel(lang), Messages::hpSyncDisabledText(lang));
    return;
  }

  if (_highPrecisionTimeModule.hasLastSuccessSync()) {
    InfoFormat::formatLocalTime(buf, sizeof(buf), _highPrecisionTimeModule.getLastSuccessSyncUs());
    sendRow(req, Messages::ntpLastSyncLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpLastSyncLabel(lang), "N/A");
  }

  unsigned long nextSyncMs = 0;
  if (_highPrecisionTimeModule.isSyncInProgress()) {
    sendRow(req, Messages::ntpNextSyncLabel(lang), Messages::ntpSyncInProgressText(lang));
  } else if (_highPrecisionTimeModule.getNextSyncInMs(nextSyncMs)) {
    InfoFormat::formatCountdown(buf, sizeof(buf), nextSyncMs);
    sendRow(req, Messages::ntpNextSyncLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpNextSyncLabel(lang), "N/A");
  }

  // IP of the last accepted sync, followed by the configured host name if it is not the IP itself
  const char* host = _highPrecisionTimeModule.getServer();
  if (_highPrecisionTimeModule.hasLastSyncServerIp()) {
    uint32_t ip = _highPrecisionTimeModule.getLastSyncServerIp(); // network byte order
    char ipBuf[16];
    snprintf(ipBuf,
             sizeof(ipBuf),
             "%u.%u.%u.%u",
             static_cast<unsigned int>(ip & 0xFF),
             static_cast<unsigned int>((ip >> 8) & 0xFF),
             static_cast<unsigned int>((ip >> 16) & 0xFF),
             static_cast<unsigned int>((ip >> 24) & 0xFF));
    if (strcmp(host, ipBuf) != 0) {
      snprintf(buf, sizeof(buf), "%s (%s)", ipBuf, host);
    } else {
      snprintf(buf, sizeof(buf), "%s", ipBuf);
    }
    sendRow(req, Messages::ntpServerLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpServerLabel(lang), host);
  }

  if (_highPrecisionTimeModule.hasLastSyncRtt()) {
    snprintf(buf, sizeof(buf), "%.2f ms", InfoFormat::normalizeZeroMs(_highPrecisionTimeModule.getLastSyncRttUs() / 1000.0));
    sendRow(req, Messages::ntpRttLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpRttLabel(lang), "N/A");
  }

  if (_highPrecisionTimeModule.hasLastSyncOffset()) {
    snprintf(buf, sizeof(buf), "%.2f ms", InfoFormat::normalizeZeroMs(_highPrecisionTimeModule.getLastSyncOffsetUs() / 1000.0));
    sendRow(req, Messages::ntpOffsetLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpOffsetLabel(lang), "N/A");
  }
}
