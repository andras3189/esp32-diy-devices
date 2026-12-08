#include "http/BasicAuthenticator.h"

#include <mbedtls/base64.h>
#include <stdio.h>
#include <string.h>

void BasicAuthenticator::setup() {
  char user[65] = "";
  char pw[65] = "";
  _preferences.begin(NVS_NAMESPACE, true);
  bool active = _preferences.getBool("active", false);
  _preferences.getBytes("user", user, sizeof(user) - 1);
  _preferences.getBytes("pw", pw, sizeof(pw) - 1);
  _preferences.end();

  if (active && user[0] != '\0' && pw[0] != '\0') {
    char credentials[132];
    int credLen = snprintf(credentials, sizeof(credentials), "%s:%s", user, pw);
    if (credLen > 0 && static_cast<size_t>(credLen) < sizeof(credentials)) {
      strcpy(_expectedAuthHeader, "Basic ");
      size_t outLen = 0;
      int rc = mbedtls_base64_encode(
          reinterpret_cast<unsigned char*>(_expectedAuthHeader + 6),
          sizeof(_expectedAuthHeader) - 6,
          &outLen,
          reinterpret_cast<const unsigned char*>(credentials),
          static_cast<size_t>(credLen));
      if (rc == 0) {
        _expectedAuthHeader[6 + outLen] = '\0';
        _enabled = true;
        return;
      }
    }
  }
  _enabled = false;
  _expectedAuthHeader[0] = '\0';
}

bool BasicAuthenticator::authenticate(httpd_req_t* req) {
  if (!_enabled) {
    return true;
  }
  char authBuf[192];
  size_t hdrLen = httpd_req_get_hdr_value_len(req, "Authorization");
  if (hdrLen > 0 && hdrLen < sizeof(authBuf)) {
    if (httpd_req_get_hdr_value_str(req, "Authorization", authBuf, sizeof(authBuf)) == ESP_OK) {
      if (strcmp(authBuf, _expectedAuthHeader) == 0) {
        return true;
      }
    }
  }
  httpd_resp_set_status(req, "401 Unauthorized");
  httpd_resp_set_type(req, "text/plain");
  httpd_resp_set_hdr(req, "Connection", "close");
  httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"Device Settings\"");
  httpd_resp_send(req, "Unauthorized", HTTPD_RESP_USE_STRLEN);
  return false;
}
