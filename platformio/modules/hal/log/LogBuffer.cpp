#include "log/LogBuffer.h"

#include <cstring>

// "[L] " + "\n" + null terminator around the uptime and the text in read()
static constexpr size_t LINE_OVERHEAD = 4 + 1 + 1;
static_assert(LogBuffer::MIN_READ_SIZE == LINE_OVERHEAD + LogBuffer::MAX_UPTIME_LENGTH + LogBuffer::MAX_TEXT_LENGTH,
              "the longest line must fit");

static constexpr size_t LEVEL_OFFSET = 0;
static constexpr size_t UPTIME_OFFSET = 1;
static constexpr size_t LENGTH_OFFSET = 9;
static_assert(LENGTH_OFFSET + 1 == LogBuffer::SLOT_HEADER_SIZE, "the text follows the length");

// Writes "<seconds>.<ms> " without null terminator, returns its length (at most MAX_UPTIME_LENGTH)
static size_t formatUptime(uint64_t uptimeMs, char* out) {
  char digits[20];
  size_t digitCount = 0;
  uint64_t seconds = uptimeMs / 1000;
  do {
    digits[digitCount++] = static_cast<char>('0' + seconds % 10);
    seconds /= 10;
  } while (seconds > 0);

  size_t length = 0;
  while (digitCount > 0) {
    out[length++] = digits[--digitCount];
  }
  uint32_t ms = static_cast<uint32_t>(uptimeMs % 1000);
  out[length++] = '.';
  out[length++] = static_cast<char>('0' + ms / 100);
  out[length++] = static_cast<char>('0' + ms / 10 % 10);
  out[length++] = static_cast<char>('0' + ms % 10);
  out[length++] = ' ';
  return length;
}

void LogBuffer::init(uint8_t* storage, size_t size) {
  lock();
  size_t slotCount = (storage != nullptr) ? size / SLOT_SIZE : 0;
  _storage = (slotCount > 0) ? storage : nullptr;
  _slotCount = slotCount;
  _nextSequence = 0;
  unlock();
}

void LogBuffer::append(LogLevel level, uint64_t uptimeMs, const char* message) {
  if (message == nullptr) {
    return;
  }
  size_t textLength = strlen(message);
  while (textLength > 0 && (message[textLength - 1] == '\n' || message[textLength - 1] == '\r')) {
    textLength--;
  }
  if (textLength > MAX_TEXT_LENGTH) {
    textLength = MAX_TEXT_LENGTH;
  }

  lock();
  if (_storage == nullptr) {
    unlock();
    return;
  }
  uint8_t* slot = slotOf(_nextSequence);
  slot[LEVEL_OFFSET] = static_cast<uint8_t>(level);
  // memcpy: the slots are not aligned
  memcpy(slot + UPTIME_OFFSET, &uptimeMs, sizeof(uptimeMs));
  slot[LENGTH_OFFSET] = static_cast<uint8_t>(textLength);
  memcpy(slot + SLOT_HEADER_SIZE, message, textLength);
  _nextSequence++;
  unlock();
}

size_t LogBuffer::read(char* out, size_t outSize) {
  uint64_t nextSequence = 0;
  return readFrom(0, out, outSize, nextSequence);
}

size_t LogBuffer::readFrom(
    uint64_t fromSequence, char* out, size_t outSize, uint64_t& nextSequence, uint64_t endSequence) {
  nextSequence = fromSequence;
  if (out == nullptr || outSize < MIN_READ_SIZE) {
    return 0;
  }
  size_t outLength = 0;
  uint64_t sequence = fromSequence;

  lock();
  // Newer than the next one: the buffer was restarted (e.g. reboot), start again from the oldest
  if (sequence > _nextSequence) {
    sequence = firstSequenceLocked();
  }
  unlock();

  // One lock per line: a concurrent append() waits for one slot copy at most
  while (true) {
    lock();
    // Overwritten (before or during this read): continue with the oldest stored one
    uint64_t firstSequence = firstSequenceLocked();
    if (sequence < firstSequence) {
      sequence = firstSequence;
    }
    if (sequence >= _nextSequence || sequence >= endSequence) {
      unlock();
      break;
    }
    const uint8_t* slot = slotOf(sequence);
    uint64_t uptimeMs = 0;
    memcpy(&uptimeMs, slot + UPTIME_OFFSET, sizeof(uptimeMs));
    char uptime[MAX_UPTIME_LENGTH];
    size_t uptimeLength = formatUptime(uptimeMs, uptime);
    size_t textLength = slot[LENGTH_OFFSET];
    // Does not fit: the next call continues with this line. With MIN_READ_SIZE the first line always fits.
    if (outLength + LINE_OVERHEAD + uptimeLength + textLength > outSize) {
      unlock();
      break;
    }
    out[outLength++] = '[';
    out[outLength++] = Logger::getLevelChar(static_cast<LogLevel>(slot[LEVEL_OFFSET]));
    out[outLength++] = ']';
    out[outLength++] = ' ';
    memcpy(out + outLength, uptime, uptimeLength);
    outLength += uptimeLength;
    memcpy(out + outLength, slot + SLOT_HEADER_SIZE, textLength);
    unlock();

    outLength += textLength;
    out[outLength++] = '\n';
    sequence++;
  }

  nextSequence = sequence;
  out[outLength] = '\0';
  return outLength;
}

size_t LogBuffer::getEntryCount() {
  lock();
  size_t count = static_cast<size_t>(_nextSequence - firstSequenceLocked());
  unlock();
  return count;
}

uint64_t LogBuffer::getFirstSequence() {
  lock();
  uint64_t sequence = firstSequenceLocked();
  unlock();
  return sequence;
}

uint64_t LogBuffer::getNextSequence() {
  lock();
  uint64_t sequence = _nextSequence;
  unlock();
  return sequence;
}

uint64_t LogBuffer::firstSequenceLocked() const {
  return (_nextSequence > _slotCount) ? _nextSequence - _slotCount : 0;
}

uint8_t* LogBuffer::slotOf(uint64_t sequence) const {
  return _storage + static_cast<size_t>(sequence % _slotCount) * SLOT_SIZE;
}
