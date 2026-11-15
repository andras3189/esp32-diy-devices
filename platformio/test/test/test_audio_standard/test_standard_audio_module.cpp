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

struct AudioConfigTestParam {
  const char* name;
  StandardAudioConfig config;
};

class StandardAudioModuleTest : public ::testing::TestWithParam<AudioConfigTestParam> {
protected:
  void SetUp() override {
    config = GetParam().config;
    ON_CALL(mockPreferences, begin(_, _)).WillByDefault(Return(true));
    ON_CALL(mockPreferences, getUInt(_, _)).WillByDefault(ReturnArg<1>());
    ON_CALL(mockDecoder, getSupportedExtension()).WillByDefault(Return(".mp3"));
    ON_CALL(mockDecoder, getEstimatedByteRate()).WillByDefault(Return(32000));
  }

  StandardAudioConfig config{};
  NiceMock<MockAudioOutput> mockOutput;
  NiceMock<MockPreferencesStorage> mockPreferences;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  NiceMock<MockAudioDecoder> mockDecoder;
};

TEST_P(StandardAudioModuleTest, DownloadFileSmallerThanRingBuffer_StoresAllBytesInRingBuffer) {
  // Smaller than ringBufSize, larger than 2x inBufSize so it reads in 3 chunks
  size_t dataSize = config.inBufSize * 2 + 500;
  std::vector<uint8_t> expectedData(dataSize);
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

TEST_P(StandardAudioModuleTest, DownloadFileLargerThanRingBuffer_DrainsInLoopHook_DownloadsAllBytes) {
  // Larger than ringBufSize in both NoPsram (16 KB) and WithPsram (4 MB) modes
  size_t dataSize = config.ringBufSize + config.inBufSize * 3;
  std::vector<uint8_t> expectedData(dataSize);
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
  std::vector<uint8_t> readChunk(config.inBufSize / 2);

  module.setOnDownloadLoop([&module, &actualData, &readChunk](size_t iteration) {
    if (iteration == 0) {
      EXPECT_STREQ(module.getDownloadState(), "RUNNING");
    }
    size_t br = module.ringBuffer().read(readChunk.data(), readChunk.size());
    actualData.insert(actualData.end(), readChunk.data(), readChunk.data() + br);
  });

  module.setup();
  module.playFile("/large.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_STREQ(module.getDownloadState(), "STOPPED");

  while (module.getBufferUsed() > 0) {
    size_t br = module.ringBuffer().read(readChunk.data(), readChunk.size());
    actualData.insert(actualData.end(), readChunk.data(), readChunk.data() + br);
  }

  EXPECT_EQ(actualData.size(), expectedData.size());
  EXPECT_EQ(actualData, expectedData);
}

TEST_P(StandardAudioModuleTest, DownloadHost_StallsBelowTimeoutThenReceives5KbAndOddChunks_DownloadsAllBytes) {
  // Total 10251 bytes (odd total size):
  // - Initially 5120 B (5 KB) available -> read in 1 chunk (WithPsram: 8 KB) or 2 chunks (NoPsram: 4 KB + 1 KB)
  // - Then 0 B available for 3 iterations (3 x 3000 ms = 9000 ms < MAX_STREAM_ZERO_READ_MS 10000 ms)
  // - Then an odd chunk of 137 B arrives
  // - Then final 4994 B (~5 KB) arrives
  std::vector<uint8_t> expectedData(10251);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>((i * 17) & 0xFF);
  }

  FakeDataStream* streamPtr = nullptr;

  TestableStandardAudioModule module(config, mockOutput, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::HOST);
    EXPECT_STREQ(path, "http://example.com/stream.mp3");
    auto stream = std::make_unique<FakeDataStream>(expectedData, 5120);
    streamPtr = stream.get();
    return stream;
  });

  size_t stallCount = 0;
  bool oddChunkAdded = false;
  bool finalChunkAdded = false;

  module.setOnDownloadLoop([&](size_t iteration) {
    (void)iteration;
    if (streamPtr->getAvailable() > 0) {
      return;
    }
    if (stallCount < 3) {
      fakeTime.advanceTime(3000);
      stallCount++;
    } else if (!oddChunkAdded) {
      streamPtr->addAvailableBytes(137);
      oddChunkAdded = true;
    } else if (!finalChunkAdded) {
      streamPtr->addAvailableBytes(4994);
      finalChunkAdded = true;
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

INSTANTIATE_TEST_SUITE_P(
    PsramAndNoPsram,
    StandardAudioModuleTest,
    ::testing::Values(
        AudioConfigTestParam{
            "NoPsram",
            StandardAudioConfig{
                .volumeChangeDurationMs = 100,
                .inBufSize = 4096,
                .bufSize = 4096,
                .ringBufSize = 16 * 1024,
                .defaultHostPrebufferMs = 500,
                .defaultFilePrebufferMs = 250}},
        AudioConfigTestParam{
            "WithPsram",
            StandardAudioConfig{
                .volumeChangeDurationMs = 100,
                .inBufSize = 8192,
                .bufSize = 8192,
                .ringBufSize = 4 * 1024 * 1024,
                .defaultHostPrebufferMs = 2000,
                .defaultFilePrebufferMs = 500}}),
    [](const ::testing::TestParamInfo<AudioConfigTestParam>& info) {
      return info.param.name;
    });

int main(int argc, char **argv) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
