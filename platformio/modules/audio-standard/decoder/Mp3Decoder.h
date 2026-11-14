#pragma once

#include <stddef.h>
#include <stdint.h>

#include "minimp3.h"
#include "AudioDecoder.h"

class Mp3Decoder : public AudioDecoder {
public:
  static constexpr size_t MAX_PCM_BYTES_PER_FRAME = MINIMP3_MAX_SAMPLES_PER_FRAME * sizeof(mp3d_sample_t);

  Mp3Decoder() = default;
  virtual ~Mp3Decoder() override = default;

  void begin(size_t totalBytes = 0) override;
  DecodeResult decode(const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize) override;
  const char* getSupportedExtension() const override { return ".mp3"; }
  size_t getEstimatedByteRate() const override { return 32 * 1024; }

  const AudioInfo& getFormat() const { return _format; }

private:
  mp3dec_t _mp3dec = {};
  AudioInfo _format = {};
  size_t _totalBytes = 0;
};
