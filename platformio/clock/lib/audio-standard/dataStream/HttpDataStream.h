#pragma once

#include "DataStream.h"

#include <WiFi.h>
#include <HTTPClient.h>

class HttpDataStream : public DataStream {
public:
    HttpDataStream(const char* url);

    int openStream() override;
    bool isConnected() override;
    size_t getAvailable() const override;
    int read(uint8_t* target, size_t bytesToRead) override;
    void closeStream() override;

private:
    const char* _url;
    HTTPClient _http;
    WiFiClient* _stream = nullptr;
    size_t _contentLength = 0;
    size_t _bytesRead = 0;
};
