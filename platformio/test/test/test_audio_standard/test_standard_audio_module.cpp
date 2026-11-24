#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "FakeDataStream.h"
#include "StandardAudioModuleTestFixture.h"
#include "TestableStandardAudioModule.h"

// Download task tests (runDownloadTaskIteration / downloadFromStream)
class StandardAudioModuleDownloadTest : public StandardAudioModuleTestBase {};

TEST_P(StandardAudioModuleDownloadTest, DownloadFileSmallerThanRingBuffer_StoresAllBytesInRingBuffer) {
  // Smaller than ringBufSize, larger than 2x inBufSize so it reads in 3 chunks
  size_t dataSize = config.inBufSize * 2 + 500;
  std::vector<uint8_t> expectedData(dataSize);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>(i & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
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
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(expectedData.size()));

  std::vector<uint8_t> actualData(expectedData.size());
  size_t bytesRead = module.ringBuffer().read(actualData.data(), actualData.size());

  EXPECT_EQ(bytesRead, expectedData.size());
  EXPECT_EQ(actualData, expectedData);
  EXPECT_EQ(module.getBufferUsed(), 0);
}

TEST_P(StandardAudioModuleDownloadTest, DownloadFileLargerThanRingBuffer_DrainsInLoopHook_DownloadsAllBytes) {
  // Larger than ringBufSize in both NoPsram (16 KB) and WithPsram (4 MB) modes
  size_t dataSize = config.ringBufSize + config.inBufSize * 3;
  std::vector<uint8_t> expectedData(dataSize);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>((i * 31) & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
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
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);

  while (module.getBufferUsed() > 0) {
    size_t br = module.ringBuffer().read(readChunk.data(), readChunk.size());
    actualData.insert(actualData.end(), readChunk.data(), readChunk.data() + br);
  }

  EXPECT_EQ(actualData.size(), expectedData.size());
  EXPECT_EQ(actualData, expectedData);
}

TEST_P(StandardAudioModuleDownloadTest, DownloadHost_StallsBelowTimeoutThenReceives5KbAndOddChunks_DownloadsAllBytes) {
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

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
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
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(expectedData.size()));

  std::vector<uint8_t> actualData(expectedData.size());
  size_t bytesRead = module.ringBuffer().read(actualData.data(), actualData.size());

  EXPECT_EQ(bytesRead, expectedData.size());
  EXPECT_EQ(actualData, expectedData);
}

TEST_P(StandardAudioModuleDownloadTest, DownloadHost_NoDataUntilMaxZeroReadTimeout_StopsWithPartialData) {
  // The stream announces 10000 B but only the first 5120 B ever arrive, then the connection stays open without data.
  // MAX_STREAM_ZERO_READ_MS is 10000 ms; the ring buffer is never full (5120 B < ringBufSize).
  static constexpr unsigned long STALL_STEP_MS = 3000;
  static constexpr unsigned long MAX_STREAM_ZERO_READ_MS = 10000;
  static constexpr size_t RECEIVED_BYTES = 5120;

  std::vector<uint8_t> streamData(10000);
  for (size_t i = 0; i < streamData.size(); i++) {
    streamData[i] = static_cast<uint8_t>((i * 13) & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&streamData](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::HOST);
    EXPECT_STREQ(path, "http://example.com/stream.mp3");
    return std::make_unique<FakeDataStream>(streamData, RECEIVED_BYTES);
  });

  unsigned long stallStartMs = 0;
  size_t stalledIterations = 0;

  module.setOnDownloadLoop([&](size_t iteration) {
    (void)iteration;
    if (module.getBufferUsed() < static_cast<int>(RECEIVED_BYTES)) {
      // still receiving the initial data
      return;
    }
    if (stalledIterations == 0) {
      stallStartMs = fakeTime.millis();
    }
    stalledIterations++;
    // Safety net: fail instead of looping forever if the timeout handling is broken
    if (stalledIterations > 100) {
      throw std::runtime_error("download loop did not exit after the zero read timeout");
    }
    fakeTime.advanceTime(STALL_STEP_MS);
  });

  module.setup();
  module.playHost("http://example.com/stream.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  // The timeout is reported as an error, which must not be overwritten by the final STOPPED
  EXPECT_EQ(module.getBufferWriteState(), BufferState::ERROR);
  EXPECT_EQ(module.getBufferWriteErrorCount(), 1U);

  // The loop exited only after the timeout elapsed, not earlier
  EXPECT_GE(fakeTime.millis() - stallStartMs, MAX_STREAM_ZERO_READ_MS);
  EXPECT_GT(stalledIterations, 1u);

  // Only the data received before the stall is in the ring buffer
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(RECEIVED_BYTES));
  std::vector<uint8_t> actualData(RECEIVED_BYTES);
  EXPECT_EQ(module.ringBuffer().read(actualData.data(), actualData.size()), RECEIVED_BYTES);
  EXPECT_EQ(actualData, std::vector<uint8_t>(streamData.begin(), streamData.begin() + RECEIVED_BYTES));
}

TEST_P(StandardAudioModuleDownloadTest, DownloadFile_BufferReadStateNotProcessing_StopsDownloadEarly) {
  // Stream has 3 chunks worth of data, but after the 1st chunk (iteration 0) _bufferReadState leaves PROCESSING.
  // The download loop must exit immediately without downloading the remaining chunks.
  size_t dataSize = config.inBufSize * 3;
  std::vector<uint8_t> streamData(dataSize);
  for (size_t i = 0; i < streamData.size(); i++) {
    streamData[i] = static_cast<uint8_t>((i * 7) & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::FILE);
    EXPECT_STREQ(path, "/test.mp3");
    return std::make_unique<FakeDataStream>(streamData);
  });

  size_t loopCount = 0;
  module.setOnDownloadLoop([&](size_t iteration) {
    loopCount++;
    if (iteration == 0) {
      module.setBufferReadState(BufferState::STOPPED);
    }
  });

  module.setup();
  module.playFile("/test.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  // Only iteration 0 ran, so only 1 chunk (config.inBufSize) was downloaded out of 3
  EXPECT_EQ(loopCount, 1u);
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(config.inBufSize));
  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);
}

TEST_P(StandardAudioModuleDownloadTest, DownloadFile_PausedBeforeCompleteThenResumed_ContinuesFromLastDownloadedByte) {
  // 3 chunks total (2x inBufSize + 500 B), fits in ringBufSize.
  // 1st run downloads only the 1st chunk (inBufSize B), then stops because _bufferReadState becomes STOPPED (pause).
  // 2nd run resumes with _resumeFromPause = true and downloads the remaining bytes starting from offset inBufSize.
  size_t dataSize = config.inBufSize * 2 + 500;
  std::vector<uint8_t> expectedData(dataSize);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>((i * 23) & 0xFF);
  }

  FakeDataStream* activeStreamPtr = nullptr;
  int firstRunStartOffset = -1;
  int secondRunStartOffset = -1;

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::FILE);
    EXPECT_STREQ(path, "/test.mp3");
    auto stream = std::make_unique<FakeDataStream>(expectedData);
    activeStreamPtr = stream.get();
    return stream;
  });

  // First run: stop after the first chunk (simulating pause setting _bufferReadState = STOPPED)
  module.setOnDownloadLoop([&](size_t iteration) {
    if (iteration == 0) {
      firstRunStartOffset = activeStreamPtr->getLastStartOffset();
      module.setBufferReadState(BufferState::STOPPED);
    }
  });

  module.setup();
  module.playFile("/test.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_EQ(firstRunStartOffset, 0);
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(config.inBufSize));
  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);

  // Second run: simulate resume state without calling pause()/resume()/playNext()
  module.setOnDownloadLoop([&](size_t iteration) {
    if (iteration == 0) {
      secondRunStartOffset = activeStreamPtr->getLastStartOffset();
    }
  });
  module.setResumeFromPause(true);
  module.setBufferReadState(BufferState::PROCESSING);
  module.setBufferWriteState(BufferState::PROCESSING);
  module.setDownloadState(DownloadTaskState::REQUEST_START);

  module.runDownloadIteration();

  // Verify the stream was reopened from _bytesDownloaded (config.inBufSize) and all bytes are now in the ring buffer
  EXPECT_EQ(secondRunStartOffset, static_cast<int>(config.inBufSize));
  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(expectedData.size()));

  std::vector<uint8_t> actualData(expectedData.size());
  size_t bytesRead = module.ringBuffer().read(actualData.data(), actualData.size());

  EXPECT_EQ(bytesRead, expectedData.size());
  EXPECT_EQ(actualData, expectedData);
}

TEST_P(StandardAudioModuleDownloadTest, DownloadFile_AlreadyFullyDownloadedThenResumed_DoesNotReopenStreamOrDownloadAgain) {
  // 1st run downloads the entire file into the ring buffer (_bytesDownloaded == _fileSize).
  // Suppose the audio task consumed part of the ring buffer before pause, then resume triggers a 2nd download run.
  // Because _resumeFromPause is true and _bytesDownloaded >= _fileSize, downloadFromStream must return immediately
  // without opening the stream or writing anything more into the ring buffer.
  size_t dataSize = config.inBufSize + 500;
  std::vector<uint8_t> expectedData(dataSize);
  for (size_t i = 0; i < expectedData.size(); i++) {
    expectedData[i] = static_cast<uint8_t>((i * 29) & 0xFF);
  }

  TestableStandardAudioModule module(config, mockOutput, mockSampleProcessor, mockPreferences, fakeTime, mockLogger);
  module.addDecoder(mockDecoder);
  module.setStreamFactory([&](DownloadSource source, const char* path) {
    EXPECT_EQ(source, DownloadSource::FILE);
    EXPECT_STREQ(path, "/test.mp3");
    return std::make_unique<FakeDataStream>(expectedData);
  });

  // First run: download the entire file completely
  module.setup();
  module.playFile("/test.mp3", 0);
  module.loop();
  module.runDownloadIteration();

  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(expectedData.size()));
  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);

  // Simulate audio task having consumed 1000 bytes from the ring buffer before pause
  static constexpr size_t CONSUMED_BEFORE_PAUSE = 1000;
  std::vector<uint8_t> consumedPart(CONSUMED_BEFORE_PAUSE);
  ASSERT_EQ(module.ringBuffer().read(consumedPart.data(), consumedPart.size()), CONSUMED_BEFORE_PAUSE);
  size_t remainingInBuffer = expectedData.size() - CONSUMED_BEFORE_PAUSE;
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(remainingInBuffer));

  // Second run: simulate resume when _bytesDownloaded >= _fileSize
  size_t secondRunLoopCount = 0;
  module.setOnDownloadLoop([&](size_t iteration) {
    (void)iteration;
    secondRunLoopCount++;
  });

  module.setResumeFromPause(true);
  module.setBufferReadState(BufferState::PROCESSING);
  module.setBufferWriteState(BufferState::PROCESSING);
  module.setDownloadState(DownloadTaskState::REQUEST_START);

  module.runDownloadIteration();

  // The while loop never ran, the ring buffer was not modified, and states returned to STOPPED
  EXPECT_EQ(secondRunLoopCount, 0u);
  EXPECT_STREQ(module.getDownloadState(), "STOPPED");
  EXPECT_EQ(module.getBufferWriteState(), BufferState::STOPPED);
  EXPECT_EQ(module.getBufferUsed(), static_cast<int>(remainingInBuffer));

  std::vector<uint8_t> remainingPart(remainingInBuffer);
  EXPECT_EQ(module.ringBuffer().read(remainingPart.data(), remainingPart.size()), remainingInBuffer);
  EXPECT_EQ(
      remainingPart,
      std::vector<uint8_t>(expectedData.begin() + CONSUMED_BEFORE_PAUSE, expectedData.end()));
}

INSTANTIATE_TEST_SUITE_P(
    PsramAndNoPsram,
    StandardAudioModuleDownloadTest,
    ::testing::Values(kNoPsramParam, kWithPsramParam),
    audioConfigParamName);
