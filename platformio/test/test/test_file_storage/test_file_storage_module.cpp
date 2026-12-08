#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "FakeDataStream.h"
#include "FakeTimeProvider.h"
#include "MockDataStream.h"
#include "MockFileSystem.h"
#include "MockLogger.h"
#include "TestableFileStorageModule.h"
#include "mock/MockFileStorageEventListener.h"

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrEq;

// ============================================================================
// 1. Initialization and request validation (setup, request*)
// ============================================================================

TEST(FileStorageModuleTest, Setup_MountsFileSystemWithFormatOnFailAndInitsTasks) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  EXPECT_CALL(mockFs, begin(true)).WillOnce(Return(true));

  module.setup();

  EXPECT_EQ(module.getInitTasksCallCount(), 1);
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Setup_WhenFileSystemMountFails_StillInitsTasks) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  EXPECT_CALL(mockFs, begin(true)).WillOnce(Return(false));

  module.setup();

  EXPECT_EQ(module.getInitTasksCallCount(), 1);
}

TEST(FileStorageModuleTest, RequestUpload_RejectsNullOrEmptyParameters) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  NiceMock<MockFileStorageEventListener> mockListener;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);
  module.setEventListener(&mockListener);

  EXPECT_CALL(mockListener, onFileStorageStateChanged()).Times(0);

  EXPECT_FALSE(module.requestUpload(nullptr, "bell.mp3"));
  EXPECT_FALSE(module.requestUpload("", "bell.mp3"));
  EXPECT_FALSE(module.requestUpload("http://example.com/bell.mp3", nullptr));
  EXPECT_FALSE(module.requestUpload("http://example.com/bell.mp3", ""));

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_EQ(module.getNotifyTasksCallCount(), 0);
  EXPECT_STREQ(module.getLastAction(), "");
}

TEST(FileStorageModuleTest, RequestDelete_RejectsNullOrEmptyFilename) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  NiceMock<MockFileStorageEventListener> mockListener;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);
  module.setEventListener(&mockListener);

  EXPECT_CALL(mockListener, onFileStorageStateChanged()).Times(0);

  EXPECT_FALSE(module.requestDelete(nullptr));
  EXPECT_FALSE(module.requestDelete(""));

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_EQ(module.getNotifyTasksCallCount(), 0);
  EXPECT_STREQ(module.getLastAction(), "");
}

TEST(FileStorageModuleTest, Requests_WhenStateIsRunning_RejectsAllRequestsAndPreservesCurrentOperation) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  // First request immediately transitions state to RUNNING on the caller thread
  EXPECT_TRUE(module.requestList());
  EXPECT_EQ(module.getState(), FileStorageTaskState::RUNNING);
  EXPECT_STREQ(module.getLastAction(), "list");
  EXPECT_EQ(module.getNotifyTasksCallCount(), 1);

  // Subsequent requests before runTaskIteration() finishes must all be rejected
  EXPECT_FALSE(module.requestUpload("http://example.com/bell.mp3", "bell.mp3"));
  EXPECT_FALSE(module.requestDelete("bell.mp3"));
  EXPECT_FALSE(module.requestList());

  EXPECT_EQ(module.getNotifyTasksCallCount(), 1);
  EXPECT_STREQ(module.getLastAction(), "list");

  // Running the task executes the original list action and returns to IDLE
  module.runTaskIteration();
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_STREQ(module.getLastAction(), "list");
  EXPECT_STREQ(module.getLastResult(), "SUCCESS");
}

TEST(FileStorageModuleTest, FilenameNormalization_PrependsLeadingSlashWhenMissingAndPreservesWhenPresent) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  // 1. Delete without leading slash -> "/bell.mp3"
  EXPECT_CALL(mockFs, exists(StrEq("/bell.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, remove(StrEq("/bell.mp3"))).WillOnce(Return(true));
  ASSERT_TRUE(module.requestDelete("bell.mp3"));
  module.runTaskIteration();

  // 2. Delete with leading slash -> "/bell.mp3"
  EXPECT_CALL(mockFs, exists(StrEq("/bell.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, remove(StrEq("/bell.mp3"))).WillOnce(Return(true));
  ASSERT_TRUE(module.requestDelete("/bell.mp3"));
  module.runTaskIteration();

  // 3. Upload without leading slash -> "/chime.mp3"
  std::vector<uint8_t> data = {1, 2, 3, 4};
  module.setStreamFactory([&data](const char*) { return std::make_unique<FakeDataStream>(data); });
  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(10000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));
  ON_CALL(mockFs, write(_, _)).WillByDefault([](const uint8_t*, size_t size) { return size; });

  EXPECT_CALL(mockFs, exists(StrEq("/chime.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, openWrite(StrEq("/chime.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, closeWrite()).Times(1);
  ASSERT_TRUE(module.requestUpload("http://example.com/chime.mp3", "chime.mp3"));
  module.runTaskIteration();

  // 4. Upload with leading slash -> "/chime.mp3"
  EXPECT_CALL(mockFs, exists(StrEq("/chime.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, openWrite(StrEq("/chime.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, closeWrite()).Times(1);
  ASSERT_TRUE(module.requestUpload("http://example.com/chime.mp3", "/chime.mp3"));
  module.runTaskIteration();
}

TEST(FileStorageModuleTest, RunTaskIteration_WithoutPendingAction_SetsErrorAndReturnsToIdle) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  module.runTaskIteration();

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_STREQ(module.getLastResult(), "ERROR");
}

// ============================================================================
// 2. Listing and deletion (runList, runDelete)
// ============================================================================

TEST(FileStorageModuleTest, List_SetsActionAndSuccess_TransitionsStateAndNotifiesListenerTwice) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  NiceMock<MockFileStorageEventListener> mockListener;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);
  module.setEventListener(&mockListener);

  std::vector<FileStorageTaskState> observedStates;
  ON_CALL(mockListener, onFileStorageStateChanged()).WillByDefault([&]() {
    observedStates.push_back(module.getState());
  });

  ASSERT_TRUE(module.requestList());
  EXPECT_EQ(module.getState(), FileStorageTaskState::RUNNING);
  EXPECT_STREQ(module.getLastAction(), "list");
  EXPECT_STREQ(module.getLastResult(), "");

  module.runTaskIteration();

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_STREQ(module.getLastAction(), "list");
  EXPECT_STREQ(module.getLastResult(), "SUCCESS");

  std::vector<FileStorageTaskState> expectedStates = {
      FileStorageTaskState::RUNNING,
      FileStorageTaskState::IDLE};
  EXPECT_EQ(observedStates, expectedStates);
}

TEST(FileStorageModuleTest, Delete_ExistingFile_RemoveSucceeds_SetsSuccess) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  EXPECT_CALL(mockFs, exists(StrEq("/alarm.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, remove(StrEq("/alarm.mp3"))).WillOnce(Return(true));

  ASSERT_TRUE(module.requestDelete("alarm.mp3"));
  EXPECT_STREQ(module.getLastAction(), "delete");
  EXPECT_STREQ(module.getLastResult(), "");

  module.runTaskIteration();

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_STREQ(module.getLastAction(), "delete");
  EXPECT_STREQ(module.getLastResult(), "SUCCESS");
}

TEST(FileStorageModuleTest, Delete_ExistingFile_RemoveFails_SetsError) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  EXPECT_CALL(mockFs, exists(StrEq("/alarm.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, remove(StrEq("/alarm.mp3"))).WillOnce(Return(false));

  ASSERT_TRUE(module.requestDelete("alarm.mp3"));
  module.runTaskIteration();

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_STREQ(module.getLastAction(), "delete");
  EXPECT_STREQ(module.getLastResult(), "ERROR");
}

TEST(FileStorageModuleTest, Delete_NonExistentFile_DoesNotCallRemoveAndSetsSuccess) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  EXPECT_CALL(mockFs, exists(StrEq("/missing.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, remove(_)).Times(0);

  ASSERT_TRUE(module.requestDelete("missing.mp3"));
  module.runTaskIteration();

  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  EXPECT_STREQ(module.getLastAction(), "delete");
  EXPECT_STREQ(module.getLastResult(), "SUCCESS");
}

// ============================================================================
// 3. Upload / download from URL (runUpload)
// ============================================================================

TEST(FileStorageModuleTest, Upload_NewFile_MultiChunkLargerThanDownloadBuffer_WritesAllBytesAndSucceeds) {
  // 2 full chunks of DOWNLOAD_BUF_SIZE (8192) + 1234 B remainder = 17618 B (3 writes total)
  size_t totalSize = FileStorageModule::DOWNLOAD_BUF_SIZE * 2 + 1234;
  std::vector<uint8_t> expectedData(totalSize);
  for (size_t i = 0; i < totalSize; i++) {
    expectedData[i] = static_cast<uint8_t>((i * 37) & 0xFF);
  }

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  FakeDataStream* streamPtr = nullptr;
  bool streamClosed = false;
  module.setStreamFactory([&](const char* url) {
    EXPECT_STREQ(url, "http://192.168.1.10/music.mp3");
    auto stream = std::make_unique<FakeDataStream>(expectedData);
    streamPtr = stream.get();
    stream->setOnClose([&streamClosed] { streamClosed = true; });
    return stream;
  });

  std::vector<uint8_t> writtenData;
  std::vector<size_t> writeChunkSizes;

  EXPECT_CALL(mockFs, exists(StrEq("/music.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, remove(_)).Times(0);
  EXPECT_CALL(mockFs, totalBytes()).WillOnce(Return(100000));
  EXPECT_CALL(mockFs, usedBytes()).WillOnce(Return(20000));
  EXPECT_CALL(mockFs, openWrite(StrEq("/music.mp3"))).WillOnce(Return(true));
  EXPECT_CALL(mockFs, write(_, _)).WillRepeatedly([&](const uint8_t* buf, size_t size) {
    writeChunkSizes.push_back(size);
    writtenData.insert(writtenData.end(), buf, buf + size);
    return size;
  });
  EXPECT_CALL(mockFs, closeWrite()).Times(1);

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/music.mp3", "music.mp3"));
  module.runTaskIteration();

  ASSERT_NE(streamPtr, nullptr);
  EXPECT_TRUE(streamClosed);
  EXPECT_EQ(writeChunkSizes.size(), 3u);
  EXPECT_EQ(writeChunkSizes[0], FileStorageModule::DOWNLOAD_BUF_SIZE);
  EXPECT_EQ(writeChunkSizes[1], FileStorageModule::DOWNLOAD_BUF_SIZE);
  EXPECT_EQ(writeChunkSizes[2], 1234u);
  EXPECT_EQ(writtenData, expectedData);
  EXPECT_EQ(module.getUploadRemainingBytes(), 0);
  EXPECT_STREQ(module.getLastAction(), "upload");
  EXPECT_STREQ(module.getLastResult(), "SUCCESS");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_ExistingTargetFile_RemovesOldFileBeforeDownloading) {
  std::vector<uint8_t> expectedData = {10, 20, 30, 40, 50};

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  module.setStreamFactory([&](const char*) {
    return std::make_unique<FakeDataStream>(expectedData);
  });

  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(10000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));

  {
    InSequence seq;
    EXPECT_CALL(mockFs, exists(StrEq("/existing.mp3"))).WillOnce(Return(true));
    EXPECT_CALL(mockFs, remove(StrEq("/existing.mp3"))).WillOnce(Return(true));
    EXPECT_CALL(mockFs, openWrite(StrEq("/existing.mp3"))).WillOnce(Return(true));
    EXPECT_CALL(mockFs, write(_, expectedData.size())).WillOnce(Return(expectedData.size()));
    EXPECT_CALL(mockFs, closeWrite()).Times(1);
  }

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/existing.mp3", "existing.mp3"));
  module.runTaskIteration();

  EXPECT_STREQ(module.getLastResult(), "SUCCESS");
}

TEST(FileStorageModuleTest, Upload_WhenCreateDataStreamReturnsNull_FailsWithoutTouchingFileWrite) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  module.setStreamFactory([](const char*) { return nullptr; });

  EXPECT_CALL(mockFs, exists(StrEq("/bell.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, openWrite(_)).Times(0);

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/bell.mp3", "bell.mp3"));
  module.runTaskIteration();

  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_WhenOpenStreamReturnsZeroOrNegative_ClosesStreamAndFails) {
  for (int openResult : {0, -1}) {
    NiceMock<MockFileSystem> mockFs;
    FakeTimeProvider fakeTime;
    NiceMock<MockLogger> mockLogger;
    TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

    module.setStreamFactory([openResult](const char*) {
      auto stream = std::make_unique<NiceMock<MockDataStream>>();
      EXPECT_CALL(*stream, openStream(0)).WillOnce(Return(openResult));
      EXPECT_CALL(*stream, closeStream()).Times(1);
      return stream;
    });

    EXPECT_CALL(mockFs, exists(StrEq("/bell.mp3"))).WillOnce(Return(false));
    EXPECT_CALL(mockFs, openWrite(_)).Times(0);

    ASSERT_TRUE(module.requestUpload("http://192.168.1.10/bell.mp3", "bell.mp3"));
    module.runTaskIteration();

    EXPECT_STREQ(module.getLastResult(), "ERROR");
    EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
  }
}

TEST(FileStorageModuleTest, Upload_WhenNotEnoughFreeSpace_ClosesStreamWithoutOpeningFileAndFails) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  module.setStreamFactory([](const char*) {
    auto stream = std::make_unique<NiceMock<MockDataStream>>();
    EXPECT_CALL(*stream, openStream(0)).WillOnce(Return(5001));
    EXPECT_CALL(*stream, closeStream()).Times(1);
    return stream;
  });

  // Free space is 50000 - 45000 = 5000 B, needed is 5001 B
  EXPECT_CALL(mockFs, exists(StrEq("/big.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, totalBytes()).WillOnce(Return(50000));
  EXPECT_CALL(mockFs, usedBytes()).WillOnce(Return(45000));
  EXPECT_CALL(mockFs, openWrite(_)).Times(0);

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/big.mp3", "big.mp3"));
  module.runTaskIteration();

  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_WhenOpenWriteFails_ClosesStreamAndFails) {
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  module.setStreamFactory([](const char*) {
    auto stream = std::make_unique<NiceMock<MockDataStream>>();
    EXPECT_CALL(*stream, openStream(0)).WillOnce(Return(1024));
    EXPECT_CALL(*stream, closeStream()).Times(1);
    return stream;
  });

  EXPECT_CALL(mockFs, exists(StrEq("/readonly.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, totalBytes()).WillOnce(Return(50000));
  EXPECT_CALL(mockFs, usedBytes()).WillOnce(Return(10000));
  EXPECT_CALL(mockFs, openWrite(StrEq("/readonly.mp3"))).WillOnce(Return(false));
  EXPECT_CALL(mockFs, write(_, _)).Times(0);

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/readonly.mp3", "readonly.mp3"));
  module.runTaskIteration();

  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_WhenFileSystemWriteReturnsShortCount_AbortsClosesAndRemovesPartialFile) {
  std::vector<uint8_t> streamData(4000, 0xAB);

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  FakeDataStream* streamPtr = nullptr;
  bool streamClosed = false;
  module.setStreamFactory([&](const char*) {
    auto stream = std::make_unique<FakeDataStream>(streamData);
    streamPtr = stream.get();
    stream->setOnClose([&streamClosed] { streamClosed = true; });
    return stream;
  });

  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(100000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));

  {
    InSequence seq;
    EXPECT_CALL(mockFs, exists(StrEq("/partial.mp3"))).WillOnce(Return(false));
    EXPECT_CALL(mockFs, openWrite(StrEq("/partial.mp3"))).WillOnce(Return(true));
    // Simulate disk write failure: only 2000 of 4000 bytes written
    EXPECT_CALL(mockFs, write(_, 4000)).WillOnce(Return(2000));
    EXPECT_CALL(mockFs, closeWrite()).Times(1);
    EXPECT_CALL(mockFs, remove(StrEq("/partial.mp3"))).WillOnce(Return(true));
  }

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/partial.mp3", "partial.mp3"));
  module.runTaskIteration();

  ASSERT_NE(streamPtr, nullptr);
  EXPECT_TRUE(streamClosed);
  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_WhenStreamDisconnectsPrematurely_ClosesAndRemovesPartialFile) {
  // Stream has 6000 B total, initially 2000 B available, then disconnects after the first read
  std::vector<uint8_t> streamData(6000, 0x5A);

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  FakeDataStream* streamPtr = nullptr;
  bool streamClosed = false;
  module.setStreamFactory([&](const char*) {
    auto stream = std::make_unique<FakeDataStream>(streamData, 2000);
    streamPtr = stream.get();
    stream->setOnClose([&streamClosed] { streamClosed = true; });
    stream->setOnRead([streamPtr](size_t) {
      streamPtr->disconnect();
    });
    return stream;
  });

  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(100000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));

  {
    InSequence seq;
    EXPECT_CALL(mockFs, exists(StrEq("/dropped.mp3"))).WillOnce(Return(false));
    EXPECT_CALL(mockFs, openWrite(StrEq("/dropped.mp3"))).WillOnce(Return(true));
    EXPECT_CALL(mockFs, write(_, 2000)).WillOnce(Return(2000));
    EXPECT_CALL(mockFs, closeWrite()).Times(1);
    EXPECT_CALL(mockFs, remove(StrEq("/dropped.mp3"))).WillOnce(Return(true));
  }

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/dropped.mp3", "dropped.mp3"));
  module.runTaskIteration();

  ASSERT_NE(streamPtr, nullptr);
  EXPECT_TRUE(streamClosed);
  EXPECT_EQ(module.getUploadRemainingBytes(), 4000);
  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_WhenStreamStallsForMaxZeroReadMs_TimesOutClosesAndRemovesPartialFile) {
  // Stream announces 6000 B, delivers first 2000 B, then stays connected with 0 available bytes
  std::vector<uint8_t> streamData(6000, 0x33);

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  unsigned long stallStartMs = 0;
  size_t stalledPolls = 0;
  FakeDataStream* streamPtr = nullptr;
  bool streamClosed = false;

  module.setStreamFactory([&](const char*) {
    // only 2000 bytes available because setAvailableBytes is never called in test later
    auto stream = std::make_unique<FakeDataStream>(streamData, 2000);
    streamPtr = stream.get();
    stream->setOnClose([&streamClosed] { streamClosed = true; });
    stream->setOnGetAvailable([&]() {
      // Once the initial 2000 B have been read, advance time on each zero-available poll
      if (module.getUploadRemainingBytes() == 4000) {
        if (stalledPolls == 0) {
          stallStartMs = fakeTime.millis();
        }
        stalledPolls++;
        if (stalledPolls > 100) {
          // prevent infinite loop in test
          throw std::runtime_error("upload loop did not exit on zero-read timeout");
        }
        fakeTime.advanceTime(3000);
      }
    });
    return stream;
  });

  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(100000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));

  {
    InSequence seq;
    EXPECT_CALL(mockFs, exists(StrEq("/stalled.mp3"))).WillOnce(Return(false));
    EXPECT_CALL(mockFs, openWrite(StrEq("/stalled.mp3"))).WillOnce(Return(true));
    EXPECT_CALL(mockFs, write(_, 2000)).WillOnce(Return(2000));
    EXPECT_CALL(mockFs, closeWrite()).Times(1);
    EXPECT_CALL(mockFs, remove(StrEq("/stalled.mp3"))).WillOnce(Return(true));
  }

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/stalled.mp3", "stalled.mp3"));
  module.runTaskIteration();

  ASSERT_NE(streamPtr, nullptr);
  EXPECT_TRUE(streamClosed);
  EXPECT_GE(fakeTime.millis() - stallStartMs, FileStorageModule::MAX_STREAM_ZERO_READ_MS);
  EXPECT_GT(stalledPolls, 1u);
  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_WhenReadReturnsZeroForMaxZeroReadMs_TimesOutClosesAndRemovesPartialFile) {
  // getAvailable() reports bytes (> 0), but read() returns 0 repeatedly until MAX_STREAM_ZERO_READ_MS elapses
  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  module.setStreamFactory([&](const char*) {
    auto stream = std::make_unique<NiceMock<MockDataStream>>();
    EXPECT_CALL(*stream, openStream(0)).WillOnce(Return(1000));
    EXPECT_CALL(*stream, isConnected()).WillRepeatedly(Return(true));
    EXPECT_CALL(*stream, getAvailable()).WillRepeatedly(Return(500));
    EXPECT_CALL(*stream, read(_, _)).WillRepeatedly([&](uint8_t*, size_t) {
      fakeTime.advanceTime(3500);
      return 0;
    });
    EXPECT_CALL(*stream, closeStream()).Times(1);
    return stream;
  });

  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(100000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));

  {
    InSequence seq;
    EXPECT_CALL(mockFs, exists(StrEq("/zeroread.mp3"))).WillOnce(Return(false));
    EXPECT_CALL(mockFs, openWrite(StrEq("/zeroread.mp3"))).WillOnce(Return(true));
    EXPECT_CALL(mockFs, write(_, _)).Times(0);
    EXPECT_CALL(mockFs, closeWrite()).Times(1);
    EXPECT_CALL(mockFs, remove(StrEq("/zeroread.mp3"))).WillOnce(Return(true));
  }

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/zeroread.mp3", "zeroread.mp3"));
  module.runTaskIteration();

  EXPECT_STREQ(module.getLastResult(), "ERROR");
  EXPECT_EQ(module.getState(), FileStorageTaskState::IDLE);
}

TEST(FileStorageModuleTest, Upload_ProgressNotification_ThrottledAt1000MsAndGuaranteedOnZeroRemaining) {
  // 3000 B total delivered in three 1000 B chunks:
  // - Initial remaining = 3000 at t = 2000 ms (2000 - 0 > 1000 ms) -> notifies (3000)
  // - Chunk 1 (1000 B) read at t = 2500 ms (2500 - 2000 = 500 <= 1000 ms) -> throttled (no notify for 2000)
  // - Chunk 2 (1000 B) read at t = 3100 ms (3100 - 2000 = 1100 > 1000 ms) -> notifies (1000)
  // - Chunk 3 (1000 B) read at t = 3300 ms (3300 - 3100 = 200 <= 1000 ms, but remaining == 0) -> notifies (0)
  std::vector<uint8_t> streamData(3000, 0x77);

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  fakeTime.setTime(2000);
  NiceMock<MockLogger> mockLogger;
  NiceMock<MockFileStorageEventListener> mockListener;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);
  module.setEventListener(&mockListener);

  std::vector<int> notifiedRemainingBytes;
  ON_CALL(mockListener, onUploadRemainingChanged()).WillByDefault([&]() {
    notifiedRemainingBytes.push_back(module.getUploadRemainingBytes());
  });

  size_t chunksRead = 0;
  FakeDataStream* streamPtr = nullptr;
  module.setStreamFactory([&](const char*) {
    auto stream = std::make_unique<FakeDataStream>(streamData, 1000);
    streamPtr = stream.get();
    stream->setOnRead([&](size_t) {
      chunksRead++;
      if (chunksRead == 1) {
        fakeTime.setTime(2500);
        streamPtr->addAvailableBytes(1000);
      } else if (chunksRead == 2) {
        fakeTime.setTime(3100);
        streamPtr->addAvailableBytes(1000);
      } else if (chunksRead == 3) {
        fakeTime.setTime(3300);
      }
    });
    return stream;
  });

  ON_CALL(mockFs, exists(_)).WillByDefault(Return(false));
  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(100000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));
  ON_CALL(mockFs, openWrite(_)).WillByDefault(Return(true));
  ON_CALL(mockFs, write(_, _)).WillByDefault([](const uint8_t*, size_t size) { return size; });

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/track.mp3", "track.mp3"));
  module.runTaskIteration();

  EXPECT_STREQ(module.getLastResult(), "SUCCESS");
  std::vector<int> expectedNotifications = {3000, 1000, 0};
  EXPECT_EQ(notifiedRemainingBytes, expectedNotifications);
}

TEST(FileStorageModuleTest, Upload_PeriodicTaskDelay_CallsTaskDelay5WhenMoreThan200MsElapsed) {
  std::vector<uint8_t> streamData(2000, 0x42);

  NiceMock<MockFileSystem> mockFs;
  FakeTimeProvider fakeTime;
  fakeTime.setTime(1000);
  NiceMock<MockLogger> mockLogger;
  TestableFileStorageModule module(mockFs, fakeTime, mockLogger);

  size_t chunksRead = 0;
  FakeDataStream* streamPtr = nullptr;
  module.setStreamFactory([&](const char*) {
    auto stream = std::make_unique<FakeDataStream>(streamData, 1000);
    streamPtr = stream.get();
    stream->setOnRead([&](size_t) {
      chunksRead++;
      if (chunksRead == 1) {
        // Advance 250 ms (> 200 ms) so the loop executes taskDelay(5)
        fakeTime.advanceTime(250);
        streamPtr->addAvailableBytes(1000);
      } else if (chunksRead == 2) {
        // Advance only 100 ms (<= 200 ms) so no second taskDelay(5) is triggered
        fakeTime.advanceTime(100);
      }
    });
    return stream;
  });

  ON_CALL(mockFs, exists(_)).WillByDefault(Return(false));
  ON_CALL(mockFs, totalBytes()).WillByDefault(Return(100000));
  ON_CALL(mockFs, usedBytes()).WillByDefault(Return(0));
  ON_CALL(mockFs, openWrite(_)).WillByDefault(Return(true));
  ON_CALL(mockFs, write(_, _)).WillByDefault([](const uint8_t*, size_t size) { return size; });

  ASSERT_TRUE(module.requestUpload("http://192.168.1.10/delay.mp3", "delay.mp3"));
  module.runTaskIteration();

  // Expected delays: 50 ms (runTaskIteration), 50 ms (runUpload), and one 5 ms periodic delay
  std::vector<uint32_t> expectedDelays = {50, 50, 5};
  EXPECT_EQ(module.getTaskDelays(), expectedDelays);
}
