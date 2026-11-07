#include "HttpDataStream.h"

HttpDataStream::HttpDataStream(const char* url) : _url(url) {
}

int HttpDataStream::openStream() {
  if (!_http.begin(_url)) {
    return 0;
  }
  if (_http.GET() != HTTP_CODE_OK) {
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
  return len;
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
