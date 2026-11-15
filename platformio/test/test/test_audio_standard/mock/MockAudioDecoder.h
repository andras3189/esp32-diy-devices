#pragma once

#include <gmock/gmock.h>

#include "decoder/AudioDecoder.h"

class MockAudioDecoder : public AudioDecoder {
public:
  MOCK_METHOD(void, begin, (size_t totalBytes), (override));
  MOCK_METHOD(DecodeResult, decode, (const uint8_t* in, size_t inSize, uint8_t* pcmOut, size_t pcmMaxSize), (override));
  MOCK_METHOD(const char*, getSupportedExtension, (), (const, override));
  MOCK_METHOD(size_t, getEstimatedByteRate, (), (const, override));
};
