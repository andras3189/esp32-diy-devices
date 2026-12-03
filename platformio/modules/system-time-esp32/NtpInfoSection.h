#pragma once

#include "SystemTimeModule.h"
#include "http/InfoSection.h"

class NtpInfoSection : public InfoSection {
public:
  explicit NtpInfoSection(const SystemTimeModule& systemTimeModule);
  void renderHtml(httpd_req_t* req, Language lang) override;

private:
  const SystemTimeModule& _systemTimeModule;

  static void formatCountdown(char* out, size_t outSize, unsigned long remainingMs);
};
