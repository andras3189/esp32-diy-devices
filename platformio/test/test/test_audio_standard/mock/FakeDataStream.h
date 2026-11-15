#pragma once

#include <algorithm>
#include <cstring>
#include <vector>

#include "dataStream/DataStream.h"

class FakeDataStream : public DataStream {
public:
  explicit FakeDataStream(std::vector<uint8_t> data) : _data(std::move(data)) {}

  int openStream(int startOffset) override {
    if (startOffset < 0 || static_cast<size_t>(startOffset) > _data.size()) {
      return 0;
    }
    _pos = static_cast<size_t>(startOffset);
    _connected = true;
    return static_cast<int>(_data.size());
  }

  bool isConnected() override {
    return _connected;
  }

  size_t getAvailable() const override {
    if (!_connected || _pos >= _data.size()) {
      return 0;
    }
    return _data.size() - _pos;
  }

  int read(uint8_t* target, size_t bytesToRead) override {
    if (!_connected || target == nullptr || _pos >= _data.size()) {
      return 0;
    }
    size_t toCopy = std::min(bytesToRead, _data.size() - _pos);
    std::memcpy(target, _data.data() + _pos, toCopy);
    _pos += toCopy;
    return static_cast<int>(toCopy);
  }

  void closeStream() override {
    _connected = false;
  }

private:
  std::vector<uint8_t> _data;
  size_t _pos = 0;
  bool _connected = false;
};
