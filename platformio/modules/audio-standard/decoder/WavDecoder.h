#pragma once

#include <stddef.h>
#include <stdint.h>

#include "AudioDecoder.h"
#include "types/WavDecoderState.h"

class WavDecoder : public AudioDecoder {
public:
  WavDecoder() = default;
  virtual ~WavDecoder() override = default;

  void begin(size_t totalBytes = 0) override;
  DecodeResult decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) override;
  const char* getSupportedExtension() const override { return ".wav"; }
  size_t getEstimatedByteRate() const override { return 176 * 1024; }

  bool isHeaderParsed() const { return _headerParsed; }
  bool isValid() const { return _state != WavDecoderState::INVALID; }
  uint16_t getBlockAlign() const { return _blockAlign; }
  const AudioInfo& getFormat() const { return _format; }

private:

  size_t _processBytes = 0;
  size_t _skipBytes = 0;
  uint32_t _chunkSize = 0;
  bool _headerParsed = false;
  bool _isFloat = false;
  AudioInfo _format = {};
  uint16_t _blockAlign = 0;
  uint16_t _outBlockAlign = 0;
  size_t _totalBytes = 0;

  WavDecoderState _state = WavDecoderState::START;

  bool parseHeader(const uint8_t* in);
  void decodeDataChunk(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize, DecodeResult& result);
  void setError(DecodeResult& result);
};
