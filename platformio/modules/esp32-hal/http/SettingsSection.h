#pragma once

#include <esp_http_server.h>

#include "Messages.h"
#include "http/HttpFormParser.h"

class SettingsSection {
public:
  virtual ~SettingsSection() = default;
  virtual void renderHtml(httpd_req_t* req, Language lang) = 0;
  virtual void save(const HttpFormParser& form) = 0;
};
