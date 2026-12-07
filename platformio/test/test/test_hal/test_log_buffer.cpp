#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "log/LogBuffer.h"

namespace {

std::string readAll(LogBuffer& buffer, size_t outSize = 4096) {
  std::string out(outSize, '\0');
  size_t length = buffer.read(&out[0], outSize);
  EXPECT_EQ(out[length], '\0');
  return out.substr(0, length);
}

size_t entrySize(const std::string& text) {
  return LogBuffer::ENTRY_HEADER_SIZE + text.size();
}

} // namespace

TEST(LogBufferTest, WithoutInit_AppendAndReadDoNothing) {
  LogBuffer buffer;
  buffer.append(LogLevel::INFO, "hello\n");
  EXPECT_EQ(buffer.getEntryCount(), 0u);
  EXPECT_EQ(readAll(buffer), "");
}

TEST(LogBufferTest, InitWithTooSmallSize_AppendDoesNothing) {
  uint8_t storage[LogBuffer::ENTRY_HEADER_SIZE];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "x");
  EXPECT_EQ(buffer.getEntryCount(), 0u);
}

TEST(LogBufferTest, Read_ReturnsMessagesFromOldestWithLevel) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  buffer.append(LogLevel::INFO, "first\n");
  buffer.append(LogLevel::ERROR, "second\n");
  buffer.append(LogLevel::DEBUG, "third");

  EXPECT_EQ(buffer.getEntryCount(), 3u);
  EXPECT_EQ(readAll(buffer), "[I] first\n[E] second\n[D] third\n");
}

TEST(LogBufferTest, Read_DoesNotRemoveMessages) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::WARN, "kept");

  EXPECT_EQ(readAll(buffer), "[W] kept\n");
  EXPECT_EQ(readAll(buffer), "[W] kept\n");
}

TEST(LogBufferTest, Append_StripsTrailingNewLinesOnly) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  buffer.append(LogLevel::INFO, "a\nb\r\n\n");
  buffer.append(LogLevel::INFO, "\n");

  EXPECT_EQ(readAll(buffer), "[I] a\nb\n[I] \n");
}

TEST(LogBufferTest, Append_NullMessageIsIgnored) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, nullptr);
  EXPECT_EQ(buffer.getEntryCount(), 0u);
}

TEST(LogBufferTest, Full_DropsOldestMessages) {
  // Room for exactly two "msgN" entries
  uint8_t storage[2 * (LogBuffer::ENTRY_HEADER_SIZE + 4)];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  buffer.append(LogLevel::INFO, "msg1");
  buffer.append(LogLevel::INFO, "msg2");
  buffer.append(LogLevel::INFO, "msg3");

  EXPECT_EQ(buffer.getEntryCount(), 2u);
  EXPECT_EQ(readAll(buffer), "[I] msg2\n[I] msg3\n");
}

TEST(LogBufferTest, LongMessage_DropsAsManyOldMessagesAsNeeded) {
  uint8_t storage[40];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  buffer.append(LogLevel::INFO, "aaaa");
  buffer.append(LogLevel::INFO, "bbbb");
  buffer.append(LogLevel::INFO, "cccc");
  std::string longText(30, 'x');
  buffer.append(LogLevel::WARN, longText.c_str());

  // 40 - 33 = 7 bytes left: only "cccc" (7 bytes) fits next to it
  EXPECT_EQ(buffer.getEntryCount(), 2u);
  EXPECT_EQ(readAll(buffer), "[I] cccc\n[W] " + longText + "\n");
}

TEST(LogBufferTest, WrapAround_KeepsMessagesIntact) {
  // Odd size, so entries and headers are split at the end of the storage in many different ways
  uint8_t storage[23];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  std::string expectedLast;
  std::string expectedPrevious;
  for (int i = 0; i < 100; i++) {
    std::string text = "m" + std::to_string(i);
    buffer.append(LogLevel::INFO, text.c_str());
    expectedPrevious = expectedLast;
    expectedLast = text;

    std::string expected = "[I] " + expectedLast + "\n";
    if (!expectedPrevious.empty() && entrySize(expectedPrevious) + entrySize(expectedLast) <= sizeof(storage)) {
      expected = "[I] " + expectedPrevious + "\n" + expected;
    }
    std::string actual = readAll(buffer);
    // Three short entries may fit as well: compare the end
    ASSERT_GE(actual.size(), expected.size()) << "i=" << i;
    EXPECT_EQ(actual.substr(actual.size() - expected.size()), expected) << "i=" << i;
  }
}

TEST(LogBufferTest, MessageLongerThanBuffer_IsTruncatedToFit) {
  uint8_t storage[16];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  buffer.append(LogLevel::INFO, "old");
  buffer.append(LogLevel::ERROR, "0123456789abcdefghij");

  EXPECT_EQ(buffer.getEntryCount(), 1u);
  EXPECT_EQ(readAll(buffer), "[E] 0123456789abc\n");
}

TEST(LogBufferTest, Read_CopiesOnlyWholeLinesThatFit) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "first");
  buffer.append(LogLevel::INFO, "second");

  // "[I] first\n" is 10 characters, + null terminator = 11; the second line does not fit
  EXPECT_EQ(readAll(buffer, 11), "[I] first\n");
}

TEST(LogBufferTest, Read_TruncatesFirstLineWhenNotEvenThatFits) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "first");

  EXPECT_EQ(readAll(buffer, 10), "[I] firs\n");
  // "[I] \n" + null terminator: no room for any text, nothing is copied
  EXPECT_EQ(readAll(buffer, 6), "");
  EXPECT_EQ(readAll(buffer, 7), "[I] f\n");
}

TEST(LogBufferTest, Read_ZeroSizeOutputReturnsZero) {
  uint8_t storage[64];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "x");

  char out[1] = {'z'};
  EXPECT_EQ(buffer.read(out, 0), 0u);
  EXPECT_EQ(out[0], 'z');
}

TEST(LogBufferTest, Init_ClearsStoredMessages) {
  uint8_t storage[64];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "x");

  buffer.init(storage, sizeof(storage));

  EXPECT_EQ(buffer.getEntryCount(), 0u);
  EXPECT_EQ(readAll(buffer), "");
}

TEST(LogBufferTest, Sequence_StartsAtZeroAndIncrementsPerStoredMessage) {
  uint8_t storage[64];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  EXPECT_EQ(buffer.getFirstSequence(), 0u);
  EXPECT_EQ(buffer.getNextSequence(), 0u);

  buffer.append(LogLevel::INFO, "a");
  buffer.append(LogLevel::INFO, "b");

  EXPECT_EQ(buffer.getFirstSequence(), 0u);
  EXPECT_EQ(buffer.getNextSequence(), 2u);
}

TEST(LogBufferTest, Sequence_FirstFollowsDroppedMessages) {
  // Room for exactly two "msgN" entries
  uint8_t storage[2 * (LogBuffer::ENTRY_HEADER_SIZE + 4)];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));

  for (int i = 0; i < 5; i++) {
    buffer.append(LogLevel::INFO, "msgX");
  }

  EXPECT_EQ(buffer.getFirstSequence(), 3u);
  EXPECT_EQ(buffer.getNextSequence(), 5u);
  EXPECT_EQ(buffer.getEntryCount(), 2u);
}

TEST(LogBufferTest, Sequence_NotIncrementedWhenMessageIsNotStored) {
  LogBuffer withoutStorage;
  withoutStorage.append(LogLevel::INFO, "x");
  EXPECT_EQ(withoutStorage.getNextSequence(), 0u);

  uint8_t storage[64];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, nullptr);
  EXPECT_EQ(buffer.getNextSequence(), 0u);
}

TEST(LogBufferTest, Init_ResetsSequence) {
  uint8_t storage[64];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "x");

  buffer.init(storage, sizeof(storage));

  EXPECT_EQ(buffer.getFirstSequence(), 0u);
  EXPECT_EQ(buffer.getNextSequence(), 0u);
}

TEST(LogBufferTest, ReadFrom_ReturnsMessagesFromGivenSequence) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "m0");
  buffer.append(LogLevel::WARN, "m1");
  buffer.append(LogLevel::ERROR, "m2");

  char out[256];
  uint64_t next = 0;
  size_t length = buffer.readFrom(1, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[W] m1\n[E] m2\n");
  EXPECT_EQ(next, 3u);
}

TEST(LogBufferTest, ReadFrom_NextSequenceReturnsOnlyNewMessages) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  char out[256];
  uint64_t next = 0;

  buffer.append(LogLevel::INFO, "m0");
  buffer.readFrom(0, out, sizeof(out), next);
  EXPECT_EQ(next, 1u);

  size_t length = buffer.readFrom(next, out, sizeof(out), next);
  EXPECT_EQ(length, 0u);
  EXPECT_STREQ(out, "");
  EXPECT_EQ(next, 1u);

  buffer.append(LogLevel::INFO, "m1");
  length = buffer.readFrom(next, out, sizeof(out), next);
  EXPECT_EQ(std::string(out, length), "[I] m1\n");
  EXPECT_EQ(next, 2u);
}

TEST(LogBufferTest, ReadFrom_DroppedSequenceStartsWithOldest) {
  // Room for exactly two "msgN" entries
  uint8_t storage[2 * (LogBuffer::ENTRY_HEADER_SIZE + 4)];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  for (int i = 0; i < 5; i++) {
    std::string text = "msg" + std::to_string(i);
    buffer.append(LogLevel::INFO, text.c_str());
  }

  char out[256];
  uint64_t next = 0;
  size_t length = buffer.readFrom(1, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[I] msg3\n[I] msg4\n");
  EXPECT_EQ(next, 5u);
}

TEST(LogBufferTest, ReadFrom_SequenceNewerThanNextStartsWithOldest) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "after reboot");

  char out[256];
  uint64_t next = 0;
  size_t length = buffer.readFrom(1000, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[I] after reboot\n");
  EXPECT_EQ(next, 1u);
}

TEST(LogBufferTest, ReadFrom_SmallOutputContinuesWhereItStopped) {
  uint8_t storage[256];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "aaaa");
  buffer.append(LogLevel::INFO, "bbbb");
  buffer.append(LogLevel::INFO, "cccc");

  // One "[I] xxxx\n" line is 9 characters, + null terminator: one line per call
  char out[12];
  uint64_t next = 0;
  std::string all;
  for (int i = 0; i < 3; i++) {
    size_t length = buffer.readFrom(next, out, sizeof(out), next);
    EXPECT_EQ(length, 9u);
    all += std::string(out, length);
  }

  EXPECT_EQ(all, "[I] aaaa\n[I] bbbb\n[I] cccc\n");
  EXPECT_EQ(next, 3u);
}

TEST(LogBufferTest, ReadFrom_AfterWrapAroundFindsGivenSequence) {
  uint8_t storage[23];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  for (int i = 0; i < 50; i++) {
    std::string text = "m" + std::to_string(i);
    buffer.append(LogLevel::INFO, text.c_str());
  }

  char out[64];
  uint64_t next = 0;
  size_t length = buffer.readFrom(buffer.getNextSequence() - 1, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[I] m49\n");
  EXPECT_EQ(next, 50u);
}

TEST(LogBufferTest, ReadFrom_ZeroSizeOutputKeepsSequence) {
  uint8_t storage[64];
  LogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "x");

  char out[1];
  uint64_t next = 99;
  EXPECT_EQ(buffer.readFrom(0, out, 0, next), 0u);
  EXPECT_EQ(next, 0u);
}

namespace {

class CountingLogBuffer : public LogBuffer {
public:
  int lockCount = 0;
  int unlockCount = 0;
  bool locked = false;

protected:
  void lock() override {
    EXPECT_FALSE(locked);
    locked = true;
    lockCount++;
  }
  void unlock() override {
    EXPECT_TRUE(locked);
    locked = false;
    unlockCount++;
  }
};

} // namespace

TEST(LogBufferTest, AppendAndRead_AreLocked) {
  uint8_t storage[64];
  CountingLogBuffer buffer;
  buffer.init(storage, sizeof(storage));
  buffer.append(LogLevel::INFO, "x");
  char out[64];
  buffer.read(out, sizeof(out));

  EXPECT_EQ(buffer.lockCount, 3);
  EXPECT_EQ(buffer.unlockCount, 3);
  EXPECT_FALSE(buffer.locked);
}
