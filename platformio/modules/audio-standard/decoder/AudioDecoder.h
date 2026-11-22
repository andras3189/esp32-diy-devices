#pragma once

#include <stddef.h>
#include <stdint.h>

struct AudioInfo {
  uint32_t sampleRate = 0;
  uint8_t channels = 0;
  uint32_t byteRate = 0; // encoded (input) bytes per second, 0 if unknown yet
  uint8_t bitsPerSample = 0;
};

struct DecodeResult {
  size_t consumed = 0; // bytes processed from input buffer
  size_t pcmBytes = 0; // bytes written to output buffer
  AudioInfo format;
  bool error = false;
};

class AudioDecoder {
public:
  virtual ~AudioDecoder() = default;

  virtual void begin(size_t totalBytes) = 0;

  virtual DecodeResult decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) = 0;

  virtual const char* getSupportedExtension() const = 0;
  virtual size_t getEstimatedByteRate() const = 0;
};
