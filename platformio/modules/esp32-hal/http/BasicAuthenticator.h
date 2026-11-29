#pragma once

#include <Preferences.h>

#include "http/HttpAuthenticator.h"

class BasicAuthenticator : public HttpAuthenticator {
public:
  static constexpr const char* NVS_NAMESPACE = "auth";

  void setup() override;
  bool authenticate(httpd_req_t* req) override;

private:
  Preferences _preferences;
  bool _enabled = false;
  char _expectedAuthHeader[192] = "";
};
