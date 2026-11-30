#pragma once

#include <Preferences.h>

#include "http/BasicAuthenticator.h"
#include "http/SettingsSection.h"

class AuthSettingsSection : public SettingsSection {
public:
  static constexpr const char* NVS_NAMESPACE = BasicAuthenticator::NVS_NAMESPACE;

  void renderHtml(httpd_req_t* req, Language lang) override;
  void save(const HttpFormParser& form) override;

private:
  Preferences _preferences;
};
