#pragma once

#include "sampleProcessor/AudioSampleProcessor.h"

class StandardAudioSampleProcessor : public AudioSampleProcessor {
public:
  explicit StandardAudioSampleProcessor(size_t maxFade = 16384);
  void processSamples(
      uint8_t* inBuf,
      size_t br,
      int bytesLeftToPlay,
      int bytesPlayed,
      uint8_t volume,
      uint8_t channels) override;

private:
  size_t _maxFade;
  uint8_t _shiftAmount;
};
