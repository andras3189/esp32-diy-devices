#include "http/HttpRequestReader.h"

#include <stdint.h>

bool HttpRequestReader::readPostBody(httpd_req_t* req, char* buf, size_t bufSize) {
  if (req->content_len >= bufSize) {
    return false;
  }

  size_t totalLen = req->content_len;
  size_t received = 0;
  uint8_t timeouts = 0;
  while (received < totalLen) {
    int ret = httpd_req_recv(req, buf + received, totalLen - received);
    if (ret <= 0) {
      if (ret == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= 1) {
        continue;
      }
      return false;
    }
    timeouts = 0;
    received += static_cast<size_t>(ret);
  }
  buf[received] = '\0';
  return true;
}
