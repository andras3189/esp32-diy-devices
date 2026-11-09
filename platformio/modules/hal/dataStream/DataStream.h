#pragma once

#include <stddef.h>
#include <stdint.h>

class DataStream {
public:
  virtual ~DataStream() = default;

  virtual int openStream(int startOffset) = 0;
  virtual bool isConnected() = 0;
  virtual size_t getAvailable() const = 0;
  virtual int read(uint8_t* target, size_t bytesToRead) = 0;
  virtual void closeStream() = 0;
};
