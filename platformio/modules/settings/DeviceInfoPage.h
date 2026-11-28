#pragma once

#include <IPAddress.h>
#include <esp_http_server.h>

#include "Messages.h"

class DeviceInfoPage {
public:
  static void render(httpd_req_t* req, Language lang);

private:
  static void sendChunk(httpd_req_t* req, const char* str);
  static void sendRow(httpd_req_t* req, const char* label, const char* val);
  static void formatIp(char* out, size_t outSize, const IPAddress& ip);
};
