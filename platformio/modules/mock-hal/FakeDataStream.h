#pragma once

#include <algorithm>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>

#include "dataStream/DataStream.h"

class FakeDataStream : public DataStream {
public:
  explicit FakeDataStream(std::vector<uint8_t> data)
      : _data(std::move(data)), _initialAvailable(_data.size()), _hasCustomInitialAvailable(false) {}

  FakeDataStream(std::vector<uint8_t> data, size_t initialAvailable)
      : _data(std::move(data)), _initialAvailable(initialAvailable), _hasCustomInitialAvailable(true) {}

  int openStream(int startOffset) override {
    _lastStartOffset = startOffset;
    if (startOffset < 0 || static_cast<size_t>(startOffset) > _data.size()) {
      return 0;
    }
    _pos = static_cast<size_t>(startOffset);
    size_t remainingTotal = _data.size() - _pos;
    _availableBytes = _hasCustomInitialAvailable ? std::min(_initialAvailable, remainingTotal) : remainingTotal;
    _connected = true;
    return static_cast<int>(_data.size());
  }

  int getLastStartOffset() const {
    return _lastStartOffset;
  }

  void addAvailableBytes(size_t bytes) {
    size_t remainingTotal = (_pos < _data.size()) ? (_data.size() - _pos) : 0;
    if (_availableBytes + bytes > remainingTotal) {
      _availableBytes = remainingTotal;
    } else {
      _availableBytes += bytes;
    }
  }

  void setAvailableBytes(size_t bytes) {
    size_t remainingTotal = (_pos < _data.size()) ? (_data.size() - _pos) : 0;
    _availableBytes = std::min(bytes, remainingTotal);
  }

  void disconnect() {
    _connected = false;
  }

  void setOnGetAvailable(std::function<void()> hook) {
    _onGetAvailable = std::move(hook);
  }

  void setOnRead(std::function<void(size_t)> hook) {
    _onRead = std::move(hook);
  }

  // Called from closeStream(): the owner may delete the stream right after closing it
  void setOnClose(std::function<void()> hook) {
    _onClose = std::move(hook);
  }

  bool isConnected() override {
    return _connected;
  }

  size_t getAvailable() const override {
    if (_onGetAvailable) {
      _onGetAvailable();
    }
    if (!_connected || _pos >= _data.size()) {
      return 0;
    }
    return _availableBytes;
  }

  int read(uint8_t* target, size_t bytesToRead) override {
    if (!_connected || target == nullptr || _availableBytes == 0 || _pos >= _data.size()) {
      return 0;
    }
    size_t toCopy = std::min(bytesToRead, _availableBytes);
    std::memcpy(target, _data.data() + _pos, toCopy);
    _pos += toCopy;
    _availableBytes -= toCopy;
    if (_onRead) {
      _onRead(toCopy);
    }
    return static_cast<int>(toCopy);
  }

  void closeStream() override {
    _connected = false;
    if (_onClose) {
      _onClose();
    }
  }

private:
  std::vector<uint8_t> _data;
  size_t _pos = 0;
  int _lastStartOffset = -1;
  size_t _initialAvailable = 0;
  size_t _availableBytes = 0;
  bool _hasCustomInitialAvailable = false;
  bool _connected = false;
  std::function<void()> _onGetAvailable;
  std::function<void(size_t)> _onRead;
  std::function<void()> _onClose;
};
