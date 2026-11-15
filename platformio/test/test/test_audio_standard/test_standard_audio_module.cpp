#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "FakeTimeProvider.h"
#include "MockLogger.h"
#include "TestableStandardAudioModule.h"
#include "mock/FakeDataStream.h"
#include "mock/MockAudioDecoder.h"
#include "mock/MockAudioOutput.h"
#include "mock/MockPreferencesStorage.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnArg;

class StandardAudioModuleTest : public ::testing::Test {
protected:
  void SetUp() override {
    ON_CALL(mockPreferences, begin(_, _)).WillByDefault(Return(true));
    ON_CALL(mockPreferences, getUInt(_, _)).WillByDefault(ReturnArg<1>());
    ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(Return(".mp3"));
    ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(Return(32000));
  }

  StandardAudioConfig config{.volumeChangeDurationMs = 100};
  NiceMock<MockAudioOutput> mockOutput;
  NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  NiceMock<MockAudioDecoder> mockDecoder;
};

TEST_F(StandardAudioModuleTest, DownloadFileSmallerThanRingBuffer_StoresAllBytesInRingBuffer) {
  // 5000 bytes: smaller than RING_BUF_SIZE (16 KB), larger than IN_BUF_SIZE (4 KB) so it reads in multiple chunks
  std::vector<uint8_t> expectedData(5000);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>(i & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&expectedData](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::FILE);
    EXPECT_STREQ(path, "/test.mp3");
    return std::make_unique<FakeDataStream>(expectedData);
  });

  module.setup();
  module.playFile("/test.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(expectedData.size()));

  std::vector<uint8_t> actualData(expectedData.size());
  size_t bytesRead = module.ringBuffer().read(actualData.data(), actualData.size());

  EXPECT_EQ(bytesRead, expectedData.size());
  EXPECT_EQ(actualData, expectedData);
  EXPECT_EQ(module.getBufferUsed(), 0);
}

int main(int argc, char **argv) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
