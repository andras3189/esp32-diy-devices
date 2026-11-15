#pragma once

#include <gmock/gmock.h>

#include "output/AudioOutput.h"

class MockAudioOutput : public AudioOutput {
public:
  MOCK_METHOD(void, initConfig, (uint32_t rate, uint16_t channels), (override));
  MOCK_METHOD(void, updateConfig, (uint32_t rate, uint16_t channels), (override));
  MOCK_METHOD(bool, write, (const uint8_t* data, size_t size), (override));
  MOCK_METHOD(void, enable, (), (override));
  MOCK_METHOD(void, disable, (), (override));
};
