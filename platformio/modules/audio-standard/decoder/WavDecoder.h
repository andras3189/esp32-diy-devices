#pragma once

#include <stddef.h>
#include <stdint.h>

#include "AudioDecoder.h"

class WavDecoder : public AudioDecoder {
public:
  WavDecoder() = default;
  virtual ~WavDecoder() override = default;

  void begin(size_t totalBytes = 0) override;
  DecodeResult decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) override;
  const char* getSupportedExtension() const override { return ".wav"; }
  size_t getEstimatedByteRate() const override { return 176 * 1024; }

  bool isHeaderParsed() const { return _headerParsed; }
  bool isValid() const { return _headerValid; }
  uint16_t getBlockAlign() const { return _blockAlign; }
  const AudioInfo& getFormat() const { return _format; }

private:
  void parseHeader();

  size_t _needBytes = 0;
  size_t _padding = 0;
  bool _riffChunk = false;
  bool _fmtChunk = false;
  bool _dataChunk = false;
  bool _unknownChunk = false;
  bool _chunkHeader = true;
  bool _chunkBody = false;
  uint32_t _chunkSize = 0;
  size_t _headerBytesRead = 0;
  bool _headerParsed = false;
  bool _headerValid = false;
  AudioInfo _format = {};
  uint16_t _blockAlign = 0;
  size_t _totalBytes = 0;
};
