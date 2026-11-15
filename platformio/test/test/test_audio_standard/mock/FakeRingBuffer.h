#pragma once

#include <algorithm>
#include <cstring>
#include <vector>

#include "ringBuffer/RingBuffer.h"

class FakeRingBuffer : public RingBuffer {
public:
  bool create(size_t size) override {
    _capacity = size;
    _buffer.assign(size, 0);
    _head = 0;
    _tail = 0;
    _used = 0;
    return true;
  }

  bool drain() override {
    _head = 0;
    _tail = 0;
    _used = 0;
    return true;
  }

  bool write(const uint8_t* inBuf, size_t bytesToWrite, int ms) override {
    (void)ms;
    if (inBuf == nullptr || bytesToWrite > getFreeSize()) {
      return false;
    }
    if (bytesToWrite == 0) {
      return true;
    }
    size_t firstChunk = std::min(bytesToWrite, _capacity - _tail);
    std::memcpy(_buffer.data() + _tail, inBuf, firstChunk);
    if (bytesToWrite > firstChunk) {
      std::memcpy(_buffer.data(), inBuf + firstChunk, bytesToWrite - firstChunk);
    }
    _tail = (_tail + bytesToWrite) % _capacity;
    _used += bytesToWrite;
    return true;
  }

  size_t read(uint8_t* outBuf, size_t maxBytesToRead) override {
    if (outBuf == nullptr || _used == 0 || maxBytesToRead == 0) {
      return 0;
    }
    size_t toRead = std::min(maxBytesToRead, _used);
    size_t firstChunk = std::min(toRead, _capacity - _head);
    std::memcpy(outBuf, _buffer.data() + _head, firstChunk);
    if (toRead > firstChunk) {
      std::memcpy(outBuf + firstChunk, _buffer.data(), toRead - firstChunk);
    }
    _head = (_head + toRead) % _capacity;
    _used -= toRead;
    return toRead;
  }

  size_t getFreeSize() const override {
    return _capacity - _used;
  }

private:
  std::vector<uint8_t> _buffer;
  size_t _capacity = 0;
  size_t _head = 0;
  size_t _tail = 0;
  size_t _used = 0;
};
