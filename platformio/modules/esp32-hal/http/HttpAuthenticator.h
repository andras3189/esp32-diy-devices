#pragma once

#include <esp_http_server.h>

class HttpAuthenticator {
public:
  virtual ~HttpAuthenticator() = default;
  virtual void setup() = 0;
  virtual bool authenticate(httpd_req_t* req) = 0;
};
