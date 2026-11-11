#pragma once

#include <freertos/ringbuf.h>

#include "log/Logger.h"
#include "ringBuffer/RingBuffer.h"

class EspRingBuffer : public RingBuffer {
public:
  explicit EspRingBuffer(Logger& logger) : _logger(logger) {}

  bool create(size_t size) override;
  bool drain() override;
  bool write(const uint8_t* inBuf, size_t bytesToWrite, int ms) override;
  size_t read(uint8_t* outBuf, size_t maxBytesToRead) override;
  size_t getFreeSize() const override;

private:
  const size_t DRAIN_BUF_SIZE = 4096;
  Logger& _logger;
  RingbufHandle_t _buf_handle = nullptr;
  size_t _size = 0;
};
