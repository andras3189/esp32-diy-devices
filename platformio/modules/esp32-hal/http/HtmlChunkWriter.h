#pragma once

#include <esp_http_server.h>

class HtmlChunkWriter {
public:
  static void beginHtmlResponse(httpd_req_t* req);
  static void endHtmlResponse(httpd_req_t* req);
  static void sendChunk(httpd_req_t* req, const char* str);
  static void sendEscaped(httpd_req_t* req, const char* value);
};
