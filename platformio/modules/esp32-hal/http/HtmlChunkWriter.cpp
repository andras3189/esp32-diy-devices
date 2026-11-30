#include "http/HtmlChunkWriter.h"

void HtmlChunkWriter::beginHtmlResponse(httpd_req_t* req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Connection", "close");
}

void HtmlChunkWriter::endHtmlResponse(httpd_req_t* req) {
  httpd_resp_send_chunk(req, nullptr, 0);
}

void HtmlChunkWriter::sendChunk(httpd_req_t* req, const char* str) {
  if (str != nullptr && str[0] != '\0') {
    httpd_resp_sendstr_chunk(req, str);
  }
}

void HtmlChunkWriter::sendEscaped(httpd_req_t* req, const char* value) {
  if (value == nullptr || value[0] == '\0') {
    return;
  }
  const char* spanStart = value;
  const char* p = value;
  for (; *p != '\0'; ++p) {
    const char* escaped = nullptr;
    switch (*p) {
    case '&':
      escaped = "&amp;";
      break;
    case '<':
      escaped = "&lt;";
      break;
    case '>':
      escaped = "&gt;";
      break;
    case '"':
      escaped = "&quot;";
      break;
    case '\'':
      escaped = "&#39;";
      break;
    default:
      break;
    }
    if (escaped != nullptr) {
      if (p > spanStart) {
        httpd_resp_send_chunk(req, spanStart, p - spanStart);
      }
      httpd_resp_sendstr_chunk(req, escaped);
      spanStart = p + 1;
    }
  }
  if (p > spanStart) {
    httpd_resp_send_chunk(req, spanStart, p - spanStart);
  }
}
