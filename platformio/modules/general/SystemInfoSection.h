#pragma once

#include "http/InfoSection.h"

class SystemInfoSection : public InfoSection {
public:
  void renderHtml(httpd_req_t* req, Language lang) override;
};
