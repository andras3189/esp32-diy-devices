#pragma once

#include <stddef.h>
#include <stdint.h>

class AudioSampleProcessor {
public:
  virtual ~AudioSampleProcessor() = default;
  virtual void setMaxFade(size_t maxFade) = 0;
  virtual void processSamples(
      uint8_t* inBuf,
      size_t br,
      int bytesLeftToPlay,
      int bytesPlayed,
      uint8_t volume,
      uint8_t channels) = 0;
};
