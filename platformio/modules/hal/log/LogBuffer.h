#pragma once

#include <cstddef>
#include <cstdint>

#include "log/Logger.h"

// Keeps the latest log messages in a fixed size byte ring; when it is full, the oldest messages are dropped.
// The storage is given by the caller (no allocation here), so the platform decides where it lives (e.g. PSRAM).
// Entry layout: [level: 1 byte][text length: 2 bytes][text], the trailing new line is not stored.
class LogBuffer {
public:
  static constexpr size_t ENTRY_HEADER_SIZE = 3;

  virtual ~LogBuffer() = default;

  // Until it is called (or with nullptr / too small size), append() and read() do nothing.
  void init(uint8_t* storage, size_t size);

  void append(LogLevel level, const char* message);

  // Copies the stored messages from the oldest one as "[L] text\n" lines into out, null terminated.
  // Only whole lines are copied: it stops at the first one that does not fit. Returns the copied length.
  size_t read(char* out, size_t outSize);

  size_t getEntryCount();

protected:
  // Protects the ring from concurrent append / read calls. Nothing else may run inside.
  virtual void lock() {}
  virtual void unlock() {}

private:
  void dropOldestEntry();
  void writeBytes(size_t position, const uint8_t* data, size_t length);
  void readBytes(size_t position, uint8_t* data, size_t length) const;
  size_t readTextLength(size_t entryPosition) const;
  size_t advance(size_t position, size_t length) const;

  uint8_t* _storage = nullptr;
  size_t _size = 0;
  size_t _head = 0; // position of the oldest entry
  size_t _used = 0;
  size_t _entryCount = 0;
};
