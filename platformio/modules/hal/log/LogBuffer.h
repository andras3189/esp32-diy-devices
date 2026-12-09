#pragma once

#include <cstddef>
#include <cstdint>

#include "log/Logger.h"

// Keeps the latest log messages in fixed size slots; when all slots are used, the oldest message is overwritten.
// The storage is given by the caller (no allocation here), so the platform decides where it lives (e.g. PSRAM).
// Slot layout: [level: 1 byte][uptime ms: 8 bytes][text length: 1 byte][text], the trailing new line is not stored.
// Every stored message gets the next sequence number, and message N is always in slot N % slot count: a message
// is found without searching, and every lock only covers one slot.
class LogBuffer {
public:
  // Level, uptime ms and text length
  static constexpr size_t SLOT_HEADER_SIZE = 1 + 8 + 1;
  // Longest stored text: the longest message the Logger formats
  static constexpr size_t MAX_TEXT_LENGTH = Logger::MAX_MESSAGE_SIZE - 1;
  static constexpr size_t SLOT_SIZE = SLOT_HEADER_SIZE + MAX_TEXT_LENGTH;
  static_assert(MAX_TEXT_LENGTH <= UINT8_MAX, "the text length is stored in 1 byte");
  // Longest "<seconds>.<ms> " uptime prefix: 17 digits of UINT64_MAX / 1000, "." + 3 digits, " "
  static constexpr size_t MAX_UPTIME_LENGTH = 17 + 4 + 1;
  // Smallest output of read() / readFrom() that always fits the longest line:
  // "[L] " + uptime + text + "\n" + null terminator
  static constexpr size_t MIN_READ_SIZE = 4 + MAX_UPTIME_LENGTH + MAX_TEXT_LENGTH + 1 + 1;

  virtual ~LogBuffer() = default;

  // Uses size / SLOT_SIZE slots, the remainder at the end is not used.
  // Until it is called (or with nullptr / smaller size than one slot), append() and read() do nothing.
  void init(uint8_t* storage, size_t size);

  // uptimeMs: time since boot when the message was logged. Longer texts are truncated to MAX_TEXT_LENGTH.
  void append(LogLevel level, uint64_t uptimeMs, const char* message);

  // Copies the stored messages from the oldest one as "[L] <seconds>.<ms> text\n" lines (e.g. "[I] 12.345 text")
  // into out, null terminated.
  // Only whole lines are copied: it stops at the first one that does not fit. Returns the copied length.
  // outSize must be at least MIN_READ_SIZE, otherwise nothing is copied (and out is left unchanged).
  size_t read(char* out, size_t outSize);

  // Same as read(), but starts with the message fromSequence. If that one was already overwritten, or fromSequence
  // is newer than getNextSequence() (the buffer was restarted), it starts with the oldest stored message.
  // It stops before endSequence: messages stored later are left for the next call.
  // nextSequence is set to the sequence the next call should start with.
  size_t readFrom(
      uint64_t fromSequence, char* out, size_t outSize, uint64_t& nextSequence, uint64_t endSequence = UINT64_MAX);

  size_t getEntryCount();

  // Sequence number of the oldest stored message; equals getNextSequence() when the buffer is empty
  uint64_t getFirstSequence();
  // Sequence number the next stored message gets
  uint64_t getNextSequence();

protected:
  // Protects the slots and the sequence from concurrent calls. Nothing else may run inside.
  virtual void lock() {}
  virtual void unlock() {}

private:
  // Must be called with the lock held
  uint64_t firstSequenceLocked() const;
  uint8_t* slotOf(uint64_t sequence) const;

  uint8_t* _storage = nullptr;
  size_t _slotCount = 0;
  // 64 bit: never wraps around, even with heavy logging over years of uptime
  uint64_t _nextSequence = 0;
};
