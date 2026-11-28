#pragma once

#include <esp_http_server.h>

#include "Messages.h"
#include "http/HtmlChunkWriter.h"
#include "http/HttpFormParser.h"

class SettingsSection {
public:
  virtual ~SettingsSection() = default;
  virtual void renderHtml(httpd_req_t* req, Language lang) = 0;
  virtual void save(const HttpFormParser& form) = 0;

protected:
  static void sendChunk(httpd_req_t* req, const char* str) {
    HtmlChunkWriter::sendChunk(req, str);
  }

  static void sendValue(httpd_req_t* req, const char* value) {
    HtmlChunkWriter::sendEscaped(req, value);
  }
};
