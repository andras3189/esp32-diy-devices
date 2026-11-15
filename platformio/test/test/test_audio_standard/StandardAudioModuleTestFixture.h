#pragma once

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "FakeTimeProvider.h"
#include "MockLogger.h"
#include "StandardAudioConfig.h"
#include "mock/MockAudioDecoder.h"
#include "mock/MockAudioOutput.h"
#include "mock/MockAudioSampleProcessor.h"
#include "mock/MockPreferencesStorage.h"

struct AudioConfigTestParam {
  const char* name;
  StandardAudioConfig config;
};

// Shared base fixture for all StandardAudioModule test files (download, main loop, audio task).
// Each test file derives its own fixture from it, so test suite names stay unique.
class StandardAudioModuleTestBase : public ::testing::TestWithParam<AudioConfigTestParam> {
protected:
  void SetUp() override {
    config = GetParam().config;
    ON_CALL(mockOutput, write(::testing::_, ::testing::_)).WillByDefault(::testing::Return(true));
    ON_CALL(mockPreferences, begin(::testing::_, ::testing::_)).WillByDefault(::testing::Return(true));
    ON_CALL(mockPreferences, getUInt(::testing::_, ::testing::_)).WillByDefault(::testing::ReturnArg<1>());
    ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(::testing::Return(".mp3"));
    ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(::testing::Return(32000));
  }

  StandardAudioConfig config{};
  ::testing::NiceMock<MockAudioOutput> mockOutput;
  ::testing::NiceMock<MockAudioSampleProcessor> mockSampleProcessor;
  ::testing::NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  ::testing::NiceMock<MockLogger> mockLogger;
  ::testing::NiceMock<MockAudioDecoder> mockDecoder;
};

inline const AudioConfigTestParam kNoPsramParam{
    "NoPsram",
    StandardAudioConfig{
        .volumeChangeDurationMs = 100,
        .inBufSize = 4096,
        .bufSize = 4096,
        .ringBufSize = 16 * 1024,
        .defaultHostPrebufferMs = 500,
        .defaultFilePrebufferMs = 250,
        .maxFade = 16384}};

inline const AudioConfigTestParam kWithPsramParam{
    "WithPsram",
    StandardAudioConfig{
        .volumeChangeDurationMs = 100,
        .inBufSize = 8192,
        .bufSize = 8192,
        .ringBufSize = 4 * 1024 * 1024,
        .defaultHostPrebufferMs = 2000,
        .defaultFilePrebufferMs = 500,
        .maxFade = 16384}};

inline std::string audioConfigParamName(const ::testing::TestParamInfo<AudioConfigTestParam>& info) {
  return info.param.name;
}
