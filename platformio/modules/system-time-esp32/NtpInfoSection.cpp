#include "NtpInfoSection.h"

#include "http/InfoFormat.h"

NtpInfoSection::NtpInfoSection(const SystemTimeModule& systemTimeModule) : _systemTimeModule(systemTimeModule) {}

void NtpInfoSection::renderHtml(httpd_req_t* req, Language lang) {
  char buf[64];

  sendSectionHeader(req, Messages::ntpInfoHeader(lang));

  if (_systemTimeModule.hasLastSuccessSync()) {
    InfoFormat::formatLocalTime(buf, sizeof(buf), _systemTimeModule.getLastSuccessSyncUs());
    sendRow(req, Messages::ntpLastSyncLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpLastSyncLabel(lang), "N/A");
  }

  unsigned long nextSyncMs = 0;
  if (_systemTimeModule.getNextSyncInMs(nextSyncMs)) {
    InfoFormat::formatCountdown(buf, sizeof(buf), nextSyncMs);
    sendRow(req, Messages::ntpNextSyncLabel(lang), buf);
  } else {
    sendRow(req, Messages::ntpNextSyncLabel(lang), "N/A");
  }
}
