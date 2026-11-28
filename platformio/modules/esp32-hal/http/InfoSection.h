#pragma once

#include <esp_http_server.h>

#include "Messages.h"

class InfoSection {
public:
  virtual ~InfoSection() = default;
  virtual void renderHtml(httpd_req_t* req, Language lang) = 0;

protected:
  static void sendChunk(httpd_req_t* req, const char* str) {
    if (str != nullptr && str[0] != '\0') {
      httpd_resp_sendstr_chunk(req, str);
    }
  }

  static void sendSectionHeader(httpd_req_t* req, const char* title) {
    sendChunk(req, R"rawhtml(<h3>)rawhtml");
    sendChunk(req, title);
    sendChunk(req, R"rawhtml(</h3>)rawhtml");
  }

  static void sendRow(httpd_req_t* req, const char* label, const char* val) {
    sendChunk(req, R"rawhtml(<div class="info-row"><span class="info-label">)rawhtml");
    sendChunk(req, label);
    sendChunk(req, R"rawhtml(</span><span class="info-val">)rawhtml");
    sendChunk(req, val);
    sendChunk(req, R"rawhtml(</span></div>)rawhtml");
  }
};
