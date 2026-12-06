#pragma once

#include "HighPrecisionTimeModule.h"
#include "http/InfoSection.h"

class HighPrecisionTimeInfoSection : public InfoSection {
public:
  explicit HighPrecisionTimeInfoSection(const HighPrecisionTimeModule& highPrecisionTimeModule);
  void renderHtml(httpd_req_t* req, Language lang) override;

private:
  const HighPrecisionTimeModule& _highPrecisionTimeModule;
};
