#pragma once

#include <stddef.h>
#include <stdint.h>

class RingBuffer {
public:
  virtual ~RingBuffer() = default;
  virtual bool create(size_t size) = 0;
  virtual bool drain() = 0;
  virtual bool write(const uint8_t* inBuf, size_t bytesToWrite, int ms) = 0;
  virtual size_t read(uint8_t* outBuf, size_t maxBytesToRead) = 0;
  virtual size_t getFreeSize() const = 0;
};
