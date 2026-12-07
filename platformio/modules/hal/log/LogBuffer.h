#pragma once

#include <cstddef>
#include <cstdint>

#include "log/Logger.h"

// Keeps the latest log messages in a fixed size byte ring; when it is full, the oldest messages are dropped.
// The storage is given by the caller (no allocation here), so the platform decides where it lives (e.g. PSRAM).
// Entry layout: [level: 1 byte][text length: 2 bytes][text], the trailing new line is not stored.
// Every stored message gets the next sequence number. Entries are contiguous, so only the sequence number of the
// oldest stored entry is kept: the i-th entry from the oldest has getFirstSequence() + i.
class LogBuffer {
public:
  static constexpr size_t ENTRY_HEADER_SIZE = 3;

  virtual ~LogBuffer() = default;

  // Until it is called (or with nullptr / too small size), append() and read() do nothing.
  void init(uint8_t* storage, size_t size);

  void append(LogLevel level, const char* message);

  // Copies the stored messages from the oldest one as "[L] text\n" lines into out, null terminated.
  // Only whole lines are copied: it stops at the first one that does not fit, except when not even the first line
  // fits: that one is truncated, so the reader always gets past it. Returns the copied length.
  size_t read(char* out, size_t outSize);

  // Same as read(), but starts with the message fromSequence. If that one was already dropped, or fromSequence is
  // newer than getNextSequence() (the buffer was restarted), it starts with the oldest stored message.
  // nextSequence is set to the sequence the next call should start with.
  size_t readFrom(uint64_t fromSequence, char* out, size_t outSize, uint64_t& nextSequence);

  size_t getEntryCount();

  // Sequence number of the oldest stored message; equals getNextSequence() when the buffer is empty
  uint64_t getFirstSequence();
  // Sequence number the next stored message gets
  uint64_t getNextSequence();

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
  // 64 bit: never wraps around, even with heavy logging over years of uptime
  uint64_t _firstSequence = 0;
  uint64_t _nextSequence = 0;
};
