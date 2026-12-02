#pragma once

#include <Preferences.h>

#include "SystemTimeConfig.h"
#include "http/SettingsSection.h"

class NtpSettingsSection : public SettingsSection {
public:
  void renderHtml(httpd_req_t* req, Language lang) override;
  void save(const HttpFormParser& form) override;

private:
  Preferences _preferences;
};
