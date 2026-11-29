#pragma once

#include <esp_http_server.h>
#include <stddef.h>

class HttpRequestReader {
public:
  static bool readPostBody(httpd_req_t* req, char* buf, size_t bufSize);
};
