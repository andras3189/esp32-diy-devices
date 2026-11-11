#include "dataStream/FileDataStream.h"

#include <LittleFS.h>

FileDataStream::FileDataStream(const char* path) : _path(path) {}

int FileDataStream::openStream(int startOffset) {
  _file = LittleFS.open(_path, "r");

  // TODO check if file really exists

  if (!_file) {
    return 0;
  }

  size_t fileSize = _file.size();
  Serial.printf("File size: %i\n", fileSize);

  if (startOffset > 0) {
    _file.seek(startOffset);
  }

  return fileSize;
}

bool FileDataStream::isConnected() {
  return _file;
}

size_t FileDataStream::getAvailable() const {
  if (!_file) {
    return 0;
  }

  size_t s = _file.size();
  size_t p = _file.position();

  return (s > p) ? (s - p) : 0;
}

int FileDataStream::read(uint8_t* target, size_t bytesToRead) {
  return _file.read(target, bytesToRead);
}

void FileDataStream::closeStream() {
  if (_file) {
    _file.close();
  }
}
