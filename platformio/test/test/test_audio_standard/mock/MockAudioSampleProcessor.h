#pragma once

#include <gmock/gmock.h>

#include "sampleProcessor/AudioSampleProcessor.h"

class MockAudioSampleProcessor : public AudioSampleProcessor {
public:
  MOCK_METHOD(void, setMaxFade, (size_t maxFade), (override));
  MOCK_METHOD(
      void,
      processSamples,
      (uint8_t* inBuf, size_t br, int bytesLeftToPlay, int bytesPlayed, uint8_t volume, uint8_t channels),
      (override));
};
