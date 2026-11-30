#pragma once

#include <esp_http_server.h>

#include "Messages.h"
#include "http/HtmlChunkWriter.h"

class InfoSection {
public:
  virtual ~InfoSection() = default;
  virtual void renderHtml(httpd_req_t* req, Language lang) = 0;

protected:
  static void sendSectionHeader(httpd_req_t* req, const char* title) {
    HtmlChunkWriter::sendChunk(req, R"rawhtml(<h3>)rawhtml");
    HtmlChunkWriter::sendChunk(req, title);
    HtmlChunkWriter::sendChunk(req, R"rawhtml(</h3>)rawhtml");
  }

  static void sendRow(httpd_req_t* req, const char* label, const char* val) {
    HtmlChunkWriter::sendChunk(req, R"rawhtml(<div class="info-row"><span class="info-label">)rawhtml");
    HtmlChunkWriter::sendChunk(req, label);
    HtmlChunkWriter::sendChunk(req, R"rawhtml(</span><span class="info-val">)rawhtml");
    HtmlChunkWriter::sendEscaped(req, val);
    HtmlChunkWriter::sendChunk(req, R"rawhtml(</span></div>)rawhtml");
  }
};
