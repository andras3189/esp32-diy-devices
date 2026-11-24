#include "dataStream/HttpDataStream.h"

HttpDataStream::HttpDataStream(const char* url) : _url(url) {
}

int HttpDataStream::openStream(int startOffset) {
  if (!_http.begin(_url)) {
    return 0;
  }

  if (startOffset > 0) {
    char range[32];
    snprintf(range, sizeof(range), "bytes=%u-", startOffset);
    _http.addHeader("Range", range);
  }

  int httpCode = _http.GET();
  if (httpCode != HTTP_CODE_OK && httpCode != HTTP_CODE_PARTIAL_CONTENT) {
    _http.end();
    return 0;
  }
  // the server ignored the Range header and sends the whole file from the beginning
  if (startOffset > 0 && httpCode != HTTP_CODE_PARTIAL_CONTENT) {
    _http.end();
    return 0;
  }

  int len = _http.getSize();
  _stream = _http.getStreamPtr();
  if (!_stream) {
    _http.end();
    return 0;
  }
  if (len == 0) {
    _http.end();
    return 0;
  }
  Serial.printf("http stream size = %i\n", len);
  return (httpCode == HTTP_CODE_PARTIAL_CONTENT && len > 0) ? (len + startOffset) : len;
}

bool HttpDataStream::isConnected() {
  return _http.connected();
}

size_t HttpDataStream::getAvailable() const {
  return (_stream) ? _stream->available() : 0;
}

int HttpDataStream::read(uint8_t* target, size_t bytesToRead) {
  if (!_stream) {
    return 0;
  }
  return _stream->read(target, bytesToRead);
}

void HttpDataStream::closeStream() {
  _http.end();
}
