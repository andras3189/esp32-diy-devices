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
  // 20000 bytes: smaller than RING_BUF_SIZE (4 MB), larger than IN_BUF_SIZE (8 KB) so it reads in multiple chunks
  std::vector<uint8_t> expectedData(20000);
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

TEST_F(StandardAudioModuleTest, DownloadFileLargerThanRingBuffer_DrainsInLoopHook_DownloadsAllBytes) {
  // 5 MB: larger than RING_BUF_SIZE (4 MB with BOARD_HAS_PSRAM)
  std::vector<uint8_t> expectedData(5 * 1024 * 1024);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>((i * 31) & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&expectedData](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::FILE);
    EXPECT_STREQ(path, "/large.mp3");
    return std::make_unique<FakeDataStream>(expectedData);
  });

  std::vector<uint8_t> actualData;
  actualData.reserve(expectedData.size());
  uint8_t readChunk[4096];

  module.setOnDownloadLoop([&module, &actualData, &readChunk](size_t iteration) {
    if (iteration == 0) {
      EXPECT_STREQ(module.getDownloadState(), "RUNNING");
    }
    size_t br = module.ringBuffer().read(readChunk, sizeof(readChunk));
    actualData.insert(actualData.end(), readChunk, readChunk + br);
  });

  module.setup();
  module.playFile("/large.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_STREQ(module.getDownloadState(), "STOPPED");

  while (module.getBufferUsed() > 0) {
    size_t br = module.ringBuffer().read(readChunk, sizeof(readChunk));
    actualData.insert(actualData.end(), readChunk, readChunk + br);
  }

  EXPECT_EQ(actualData.size(), expectedData.size());
  EXPECT_EQ(actualData, expectedData);
}

TEST_F(StandardAudioModuleTest, DownloadHost_StallsBelowTimeoutThenReceives5KbAndOddChunks_DownloadsAllBytes) {
  // Total 10251 bytes (odd total size):
  // - Initially 5120 B (5 KB) available -> read in iteration 0 in one chunk (since IN_BUF_SIZE is 8192 B)
  // - Then 0 B available for 3 iterations (iterations 1, 2, 3 check timeout at 3000, 6000, 9000 ms < 10000 ms)
  // - Then an odd chunk of 137 B arrives (read in iteration 4)
  // - Then final 4994 B (~5 KB) arrives -> read in iteration 5 in one chunk
  std::vector<uint8_t> expectedData(10251);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>((i * 17) & 0xFF);
  }

  FakeDataStream* dataStreamPtr = nullptr;

  TestableStandardAudioModule module(config, mockOutput, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::HOST);
    EXPECT_STREQ(path, "http://example.com/stream.mp3");
    auto stream = std::make_unique<FakeDataStream>(expectedData, 5120);
    dataStreamPtr = stream.get();
    return stream;
  });

  module.setOnDownloadLoop([&](size_t iteration) {
    // At the end of iteration 0, the initial 5 KB (5120 B <= IN_BUF_SIZE 8192 B) has been consumed.
    // Advance time at the end of iterations 0, 1, 2 so iterations 1, 2, 3 experience 0 B reads up to 9000 ms.
    if (iteration <= 2) {
      EXPECT_EQ(dataStreamPtr->getAvailable(), 0u);
      fakeTime.advanceTime(3000);
    } else if (iteration == 3) {
      // Odd-sized chunk arrives just before 10000 ms timeout for iteration 4
      dataStreamPtr->addAvailableBytes(137);
    } else if (iteration == 4) {
      // Remaining 4994 B (~5 KB) arrives for iteration 5
      dataStreamPtr->addAvailableBytes(4994);
    }
  });

  module.setup();
  module.playHost("http://example.com/stream.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(expectedData.size()));

  std::vector<uint8_t> actualData(expectedData.size());
  size_t bytesRead = module.ringBuffer().read(actualData.data(), actualData.size());

  EXPECT_EQ(bytesRead, expectedData.size());
  EXPECT_EQ(actualData, expectedData);
}

int main(int argc, char **argv) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
