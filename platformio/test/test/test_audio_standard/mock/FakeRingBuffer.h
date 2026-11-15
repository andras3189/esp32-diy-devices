#pragma once

#include <algorithm>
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
    if (inBuf == nullptr || bytesToWrite > getFreeSize()) {
      return false;
    }
    for (size_t i = 0; i < bytesToWrite; i++) {
      _buffer[_tail] = inBuf[i];
      _tail = (_tail + 1) % _capacity;
    }
    _used += bytesToWrite;
    return true;
  }

  size_t read(uint8_t* outBuf, size_t maxBytesToRead) override {
    if (outBuf == nullptr || _used == 0 || maxBytesToRead == 0) {
      return 0;
    }
    size_t toRead = std::min(maxBytesToRead, _used);
    for (size_t i = 0; i < toRead; i++) {
      outBuf[i] = _buffer[_head];
      _head = (_head + 1) % _capacity;
    }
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
