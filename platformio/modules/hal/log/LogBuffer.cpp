#include "log/LogBuffer.h"

#include <cstring>

static constexpr size_t MAX_TEXT_LENGTH = UINT16_MAX;
// "[L] " before the text in read()
static constexpr size_t LINE_PREFIX_LENGTH = 4;

void LogBuffer::init(uint8_t* storage, size_t size) {
  lock();
  if (storage == nullptr || size <= ENTRY_HEADER_SIZE) {
    _storage = nullptr;
    _size = 0;
  } else {
    _storage = storage;
    _size = size;
  }
  _head = 0;
  _used = 0;
  _firstSequence = 0;
  _nextSequence = 0;
  unlock();
}

void LogBuffer::append(LogLevel level, const char* message) {
  if (message == nullptr) {
    return;
  }
  size_t textLength = strlen(message);
  while (textLength > 0 && (message[textLength - 1] == '\n' || message[textLength - 1] == '\r')) {
    textLength--;
  }

  lock();
  if (_storage == nullptr) {
    unlock();
    return;
  }
  size_t maxTextLength = _size - ENTRY_HEADER_SIZE;
  if (maxTextLength > MAX_TEXT_LENGTH) {
    maxTextLength = MAX_TEXT_LENGTH;
  }
  if (textLength > maxTextLength) {
    textLength = maxTextLength;
  }
  size_t entrySize = ENTRY_HEADER_SIZE + textLength;
  while (_size - _used < entrySize) {
    dropOldestEntry();
  }

  uint8_t header[ENTRY_HEADER_SIZE] = {
      static_cast<uint8_t>(level),
      static_cast<uint8_t>(textLength & 0xFF),
      static_cast<uint8_t>((textLength >> 8) & 0xFF)};
  size_t tail = advance(_head, _used);
  writeBytes(tail, header, ENTRY_HEADER_SIZE);
  writeBytes(advance(tail, ENTRY_HEADER_SIZE), reinterpret_cast<const uint8_t*>(message), textLength);
  _used += entrySize;
  _nextSequence++;
  unlock();
}

size_t LogBuffer::read(char* out, size_t outSize) {
  uint64_t nextSequence = 0;
  return readFrom(0, out, outSize, nextSequence);
}

size_t LogBuffer::readFrom(uint64_t fromSequence, char* out, size_t outSize, uint64_t& nextSequence) {
  nextSequence = fromSequence;
  if (out == nullptr || outSize == 0) {
    return 0;
  }
  size_t outLength = 0;

  lock();
  // Older than the oldest stored one: those were dropped, continue with the oldest.
  // Newer than the next one: the buffer was restarted (e.g. reboot), start again from the oldest.
  uint64_t sequence = fromSequence;
  if (sequence < _firstSequence || sequence > _nextSequence) {
    sequence = _firstSequence;
  }
  size_t position = _head;
  for (uint64_t skipped = _firstSequence; skipped < sequence; skipped++) {
    position = advance(position, ENTRY_HEADER_SIZE + readTextLength(position));
  }

  for (; sequence < _nextSequence; sequence++) {
    uint8_t level = 0;
    readBytes(position, &level, 1);
    size_t entryTextLength = readTextLength(position);
    size_t textLength = entryTextLength;
    // + 1 for the new line, + 1 for the null terminator
    if (outLength + LINE_PREFIX_LENGTH + textLength + 1 + 1 > outSize) {
      // A line longer than the whole output is truncated, otherwise the reader could never get past it
      bool firstLine = (outLength == 0);
      if (!firstLine || outSize <= LINE_PREFIX_LENGTH + 1 + 1) {
        break;
      }
      textLength = outSize - (LINE_PREFIX_LENGTH + 1 + 1);
    }
    out[outLength++] = '[';
    out[outLength++] = Logger::getLevelChar(static_cast<LogLevel>(level));
    out[outLength++] = ']';
    out[outLength++] = ' ';
    readBytes(advance(position, ENTRY_HEADER_SIZE), reinterpret_cast<uint8_t*>(out + outLength), textLength);
    outLength += textLength;
    out[outLength++] = '\n';
    position = advance(position, ENTRY_HEADER_SIZE + entryTextLength);
  }
  nextSequence = sequence;
  unlock();

  out[outLength] = '\0';
  return outLength;
}

size_t LogBuffer::getEntryCount() {
  lock();
  size_t count = static_cast<size_t>(_nextSequence - _firstSequence);
  unlock();
  return count;
}

uint64_t LogBuffer::getFirstSequence() {
  lock();
  uint64_t sequence = _firstSequence;
  unlock();
  return sequence;
}

uint64_t LogBuffer::getNextSequence() {
  lock();
  uint64_t sequence = _nextSequence;
  unlock();
  return sequence;
}

void LogBuffer::dropOldestEntry() {
  size_t entrySize = ENTRY_HEADER_SIZE + readTextLength(_head);
  _head = advance(_head, entrySize);
  _used -= entrySize;
  _firstSequence++;
}

void LogBuffer::writeBytes(size_t position, const uint8_t* data, size_t length) {
  size_t firstPart = _size - position;
  if (firstPart > length) {
    firstPart = length;
  }
  memcpy(_storage + position, data, firstPart);
  memcpy(_storage, data + firstPart, length - firstPart);
}

void LogBuffer::readBytes(size_t position, uint8_t* data, size_t length) const {
  size_t firstPart = _size - position;
  if (firstPart > length) {
    firstPart = length;
  }
  memcpy(data, _storage + position, firstPart);
  memcpy(data + firstPart, _storage, length - firstPart);
}

size_t LogBuffer::readTextLength(size_t entryPosition) const {
  uint8_t lengthBytes[2];
  readBytes(advance(entryPosition, 1), lengthBytes, 2);
  return static_cast<size_t>(lengthBytes[0]) | (static_cast<size_t>(lengthBytes[1]) << 8);
}

size_t LogBuffer::advance(size_t position, size_t length) const {
  return (position + length) % _size;
}
