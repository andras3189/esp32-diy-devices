#pragma once

#include <IPAddress.h>

#include "http/InfoSection.h"

class WifiInfoSection : public InfoSection {
public:
  void renderHtml(httpd_req_t* req, Language lang) override;

private:
  static void formatIp(char* out, size_t outSize, const IPAddress& ip);
};
