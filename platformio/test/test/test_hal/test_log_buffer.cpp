#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "log/LogBuffer.h"

namespace {

std::string readAll(LogBuffer& buffer, size_t outSize = 8192) {
  std::string out(outSize, '\0');
  size_t length = buffer.read(&out[0], outSize);
  EXPECT_EQ(out[length], '\0');
  return out.substr(0, length);
}

// Storage for slotCount slots, initialized in the buffer
class SlotStorage {
public:
  SlotStorage(LogBuffer& buffer, size_t slotCount, size_t extraBytes = 0)
      : _storage(slotCount * LogBuffer::SLOT_SIZE + extraBytes) {
    buffer.init(_storage.data(), _storage.size());
  }

private:
  std::vector<uint8_t> _storage;
};

} // namespace

TEST(LogBufferTest, WithoutInit_AppendAndReadDoNothing) {
  LogBuffer buffer;
  buffer.append(LogLevel::INFO, 0, "hello\n");
  EXPECT_EQ(buffer.getEntryCount(), 0u);
  EXPECT_EQ(readAll(buffer), "");
}

TEST(LogBufferTest, InitWithLessThanOneSlot_AppendDoesNothing) {
  std::vector<uint8_t> storage(LogBuffer::SLOT_SIZE - 1);
  LogBuffer buffer;
  buffer.init(storage.data(), storage.size());
  buffer.append(LogLevel::INFO, 0, "x");
  EXPECT_EQ(buffer.getEntryCount(), 0u);
  EXPECT_EQ(readAll(buffer), "");
}

TEST(LogBufferTest, Init_RemainderSmallerThanSlotIsNotUsed) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 2, LogBuffer::SLOT_SIZE - 1);

  buffer.append(LogLevel::INFO, 0, "a");
  buffer.append(LogLevel::INFO, 0, "b");
  buffer.append(LogLevel::INFO, 0, "c");

  EXPECT_EQ(buffer.getEntryCount(), 2u);
  EXPECT_EQ(readAll(buffer), "[I] 0.000 b\n[I] 0.000 c\n");
}

TEST(LogBufferTest, Read_ReturnsMessagesFromOldestWithLevel) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);

  buffer.append(LogLevel::INFO, 0, "first\n");
  buffer.append(LogLevel::ERROR, 0, "second\n");
  buffer.append(LogLevel::DEBUG, 0, "third");

  EXPECT_EQ(buffer.getEntryCount(), 3u);
  EXPECT_EQ(readAll(buffer), "[I] 0.000 first\n[E] 0.000 second\n[D] 0.000 third\n");
}

TEST(LogBufferTest, Read_DoesNotRemoveMessages) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::WARN, 0, "kept");

  EXPECT_EQ(readAll(buffer), "[W] 0.000 kept\n");
  EXPECT_EQ(readAll(buffer), "[W] 0.000 kept\n");
}

TEST(LogBufferTest, Read_WritesUptimeAsSecondsAndMilliseconds) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 8);

  buffer.append(LogLevel::INFO, 0, "zero");
  buffer.append(LogLevel::INFO, 7, "ms");
  buffer.append(LogLevel::INFO, 1050, "padded ms");
  buffer.append(LogLevel::INFO, 12345, "seconds");
  // Over 49.7 days: does not wrap around like a 32 bit millis()
  buffer.append(LogLevel::INFO, 5000000123ULL, "long uptime");

  EXPECT_EQ(readAll(buffer), "[I] 0.000 zero\n[I] 0.007 ms\n[I] 1.050 padded ms\n[I] 12.345 seconds\n"
                             "[I] 5000000.123 long uptime\n");
}

TEST(LogBufferTest, Read_MaxUptimeFitsMinReadSize) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  std::string longest(LogBuffer::MAX_TEXT_LENGTH, 'x');
  buffer.append(LogLevel::INFO, UINT64_MAX, longest.c_str());

  std::string expected = "[I] 18446744073709551.615 " + longest + "\n";
  EXPECT_EQ(expected.size() + 1, LogBuffer::MIN_READ_SIZE);
  EXPECT_EQ(readAll(buffer, LogBuffer::MIN_READ_SIZE), expected);
}

TEST(LogBufferTest, Append_StripsTrailingNewLinesOnly) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);

  buffer.append(LogLevel::INFO, 0, "a\nb\r\n\n");
  buffer.append(LogLevel::INFO, 0, "\n");

  EXPECT_EQ(readAll(buffer), "[I] 0.000 a\nb\n[I] 0.000 \n");
}

TEST(LogBufferTest, Append_NullMessageIsIgnored) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, nullptr);
  EXPECT_EQ(buffer.getEntryCount(), 0u);
}

TEST(LogBufferTest, Full_OverwritesOldestMessages) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 2);

  buffer.append(LogLevel::INFO, 0, "msg1");
  buffer.append(LogLevel::INFO, 0, "msg2");
  buffer.append(LogLevel::INFO, 0, "msg3");

  EXPECT_EQ(buffer.getEntryCount(), 2u);
  EXPECT_EQ(readAll(buffer), "[I] 0.000 msg2\n[I] 0.000 msg3\n");
}

TEST(LogBufferTest, WrapAround_KeepsLatestMessagesInOrder) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 3);

  for (int i = 0; i < 100; i++) {
    std::string text = "m" + std::to_string(i);
    buffer.append(LogLevel::INFO, 0, text.c_str());
  }

  EXPECT_EQ(buffer.getEntryCount(), 3u);
  EXPECT_EQ(readAll(buffer), "[I] 0.000 m97\n[I] 0.000 m98\n[I] 0.000 m99\n");
}

TEST(LogBufferTest, MessageLongerThanSlot_IsTruncatedToMaxTextLength) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 2);
  std::string longText(LogBuffer::MAX_TEXT_LENGTH + 20, 'x');

  buffer.append(LogLevel::INFO, 0, "before");
  buffer.append(LogLevel::ERROR, 0, longText.c_str());

  EXPECT_EQ(buffer.getEntryCount(), 2u);
  EXPECT_EQ(readAll(buffer), "[I] 0.000 before\n[E] 0.000 " + longText.substr(0, LogBuffer::MAX_TEXT_LENGTH) + "\n");
}

TEST(LogBufferTest, Read_CopiesOnlyWholeLinesThatFit) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  std::string first(200, 'a');
  std::string second(200, 'b');
  buffer.append(LogLevel::INFO, 0, first.c_str());
  buffer.append(LogLevel::INFO, 0, second.c_str());

  // One line is 211 characters: the second one does not fit next to the first one
  EXPECT_EQ(readAll(buffer, LogBuffer::MIN_READ_SIZE), "[I] 0.000 " + first + "\n");
}

TEST(LogBufferTest, Read_MinReadSizeFitsLongestLine) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  std::string longest(LogBuffer::MAX_TEXT_LENGTH, 'x');
  buffer.append(LogLevel::INFO, 0, longest.c_str());

  EXPECT_EQ(readAll(buffer, LogBuffer::MIN_READ_SIZE), "[I] 0.000 " + longest + "\n");
}

TEST(LogBufferTest, Read_OutputSmallerThanMinReadSizeCopiesNothing) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, "x");

  std::string out(LogBuffer::MIN_READ_SIZE - 1, 'z');
  EXPECT_EQ(buffer.read(&out[0], out.size()), 0u);
  EXPECT_EQ(out, std::string(LogBuffer::MIN_READ_SIZE - 1, 'z'));

  char empty[1] = {'z'};
  EXPECT_EQ(buffer.read(empty, 0), 0u);
  EXPECT_EQ(empty[0], 'z');
}

TEST(LogBufferTest, Init_ClearsStoredMessages) {
  std::vector<uint8_t> storage(4 * LogBuffer::SLOT_SIZE);
  LogBuffer buffer;
  buffer.init(storage.data(), storage.size());
  buffer.append(LogLevel::INFO, 0, "x");

  buffer.init(storage.data(), storage.size());

  EXPECT_EQ(buffer.getEntryCount(), 0u);
  EXPECT_EQ(readAll(buffer), "");
}

TEST(LogBufferTest, Sequence_StartsAtZeroAndIncrementsPerStoredMessage) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  EXPECT_EQ(buffer.getFirstSequence(), 0u);
  EXPECT_EQ(buffer.getNextSequence(), 0u);

  buffer.append(LogLevel::INFO, 0, "a");
  buffer.append(LogLevel::INFO, 0, "b");

  EXPECT_EQ(buffer.getFirstSequence(), 0u);
  EXPECT_EQ(buffer.getNextSequence(), 2u);
}

TEST(LogBufferTest, Sequence_FirstFollowsOverwrittenMessages) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 2);

  for (int i = 0; i < 5; i++) {
    buffer.append(LogLevel::INFO, 0, "msgX");
  }

  EXPECT_EQ(buffer.getFirstSequence(), 3u);
  EXPECT_EQ(buffer.getNextSequence(), 5u);
  EXPECT_EQ(buffer.getEntryCount(), 2u);
}

TEST(LogBufferTest, Sequence_NotIncrementedWhenMessageIsNotStored) {
  LogBuffer withoutStorage;
  withoutStorage.append(LogLevel::INFO, 0, "x");
  EXPECT_EQ(withoutStorage.getNextSequence(), 0u);

  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, nullptr);
  EXPECT_EQ(buffer.getNextSequence(), 0u);
}

TEST(LogBufferTest, Init_ResetsSequence) {
  std::vector<uint8_t> storage(4 * LogBuffer::SLOT_SIZE);
  LogBuffer buffer;
  buffer.init(storage.data(), storage.size());
  buffer.append(LogLevel::INFO, 0, "x");

  buffer.init(storage.data(), storage.size());

  EXPECT_EQ(buffer.getFirstSequence(), 0u);
  EXPECT_EQ(buffer.getNextSequence(), 0u);
}

TEST(LogBufferTest, ReadFrom_ReturnsMessagesFromGivenSequence) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, "m0");
  buffer.append(LogLevel::WARN, 0, "m1");
  buffer.append(LogLevel::ERROR, 0, "m2");

  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  size_t length = buffer.readFrom(1, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[W] 0.000 m1\n[E] 0.000 m2\n");
  EXPECT_EQ(next, 3u);
}

TEST(LogBufferTest, ReadFrom_NextSequenceReturnsOnlyNewMessages) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;

  buffer.append(LogLevel::INFO, 0, "m0");
  buffer.readFrom(0, out, sizeof(out), next);
  EXPECT_EQ(next, 1u);

  size_t length = buffer.readFrom(next, out, sizeof(out), next);
  EXPECT_EQ(length, 0u);
  EXPECT_STREQ(out, "");
  EXPECT_EQ(next, 1u);

  buffer.append(LogLevel::INFO, 0, "m1");
  length = buffer.readFrom(next, out, sizeof(out), next);
  EXPECT_EQ(std::string(out, length), "[I] 0.000 m1\n");
  EXPECT_EQ(next, 2u);
}

TEST(LogBufferTest, ReadFrom_OverwrittenSequenceStartsWithOldest) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 2);
  for (int i = 0; i < 5; i++) {
    std::string text = "msg" + std::to_string(i);
    buffer.append(LogLevel::INFO, 0, text.c_str());
  }

  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  size_t length = buffer.readFrom(1, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[I] 0.000 msg3\n[I] 0.000 msg4\n");
  EXPECT_EQ(next, 5u);
}

TEST(LogBufferTest, ReadFrom_SequenceNewerThanNextStartsWithOldest) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, "after reboot");

  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  size_t length = buffer.readFrom(1000, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[I] 0.000 after reboot\n");
  EXPECT_EQ(next, 1u);
}

TEST(LogBufferTest, ReadFrom_SmallOutputContinuesWhereItStopped) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  std::string a(200, 'a');
  std::string b(200, 'b');
  std::string c(200, 'c');
  buffer.append(LogLevel::INFO, 0, a.c_str());
  buffer.append(LogLevel::INFO, 0, b.c_str());
  buffer.append(LogLevel::INFO, 0, c.c_str());

  // Two 200 character lines do not fit in MIN_READ_SIZE: one line per call
  char out[LogBuffer::MIN_READ_SIZE];
  uint64_t next = 0;
  std::string all;
  for (int i = 0; i < 3; i++) {
    size_t length = buffer.readFrom(next, out, sizeof(out), next);
    EXPECT_EQ(length, 211u);
    all += std::string(out, length);
  }

  EXPECT_EQ(all, "[I] 0.000 " + a + "\n[I] 0.000 " + b + "\n[I] 0.000 " + c + "\n");
  EXPECT_EQ(next, 3u);
}

TEST(LogBufferTest, ReadFrom_AfterWrapAroundFindsGivenSequence) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 3);
  for (int i = 0; i < 50; i++) {
    std::string text = "m" + std::to_string(i);
    buffer.append(LogLevel::INFO, 0, text.c_str());
  }

  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  size_t length = buffer.readFrom(48, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length), "[I] 0.000 m48\n[I] 0.000 m49\n");
  EXPECT_EQ(next, 50u);
}

TEST(LogBufferTest, ReadFrom_ZeroSizeOutputKeepsSequence) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, "x");

  char out[1];
  uint64_t next = 99;
  EXPECT_EQ(buffer.readFrom(0, out, 0, next), 0u);
  EXPECT_EQ(next, 0u);
}

TEST(LogBufferTest, ReadFrom_StopsBeforeEndSequence) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, "m0");
  buffer.append(LogLevel::INFO, 0, "m1");
  buffer.append(LogLevel::INFO, 0, "m2");

  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  size_t length = buffer.readFrom(0, out, sizeof(out), next, 2);

  EXPECT_EQ(std::string(out, length), "[I] 0.000 m0\n[I] 0.000 m1\n");
  EXPECT_EQ(next, 2u);

  length = buffer.readFrom(next, out, sizeof(out), next, 2);
  EXPECT_EQ(length, 0u);
  EXPECT_EQ(next, 2u);
}

TEST(LogBufferTest, ReadFrom_EndSequenceAlreadyOverwrittenReturnsNothing) {
  LogBuffer buffer;
  SlotStorage storage(buffer, 2);
  for (int i = 0; i < 5; i++) {
    buffer.append(LogLevel::INFO, 0, "m");
  }

  // The oldest stored one (3) is already past the end
  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  EXPECT_EQ(buffer.readFrom(0, out, sizeof(out), next, 2), 0u);
  EXPECT_STREQ(out, "");
  EXPECT_EQ(next, 3u);
}

namespace {

// Checks the lock usage, and appends one message after every unlock (also during a read), as a concurrent task would
class TestLogBuffer : public LogBuffer {
public:
  int lockCount = 0;
  int unlockCount = 0;
  bool locked = false;
  int appendOnUnlockCount = 0;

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
    if (appendOnUnlockCount > 0 && !_appending) {
      appendOnUnlockCount--;
      std::string text = "new" + std::to_string(appendOnUnlockCount);
      _appending = true;
      append(LogLevel::INFO, 0, text.c_str());
      _appending = false;
    }
  }

private:
  bool _appending = false;
};

} // namespace

TEST(LogBufferTest, AppendAndRead_LocksAreBalancedAndNotNested) {
  TestLogBuffer buffer;
  SlotStorage storage(buffer, 4);
  buffer.append(LogLevel::INFO, 0, "x");
  buffer.append(LogLevel::INFO, 0, "y");
  char out[LogBuffer::MIN_READ_SIZE * 2];
  buffer.read(out, sizeof(out));

  EXPECT_GT(buffer.lockCount, 0);
  EXPECT_EQ(buffer.lockCount, buffer.unlockCount);
  EXPECT_FALSE(buffer.locked);
}

TEST(LogBufferTest, ReadFrom_MessagesOverwrittenDuringReadAreSkipped) {
  TestLogBuffer buffer;
  SlotStorage storage(buffer, 3);
  buffer.append(LogLevel::INFO, 0, "old0");
  buffer.append(LogLevel::INFO, 0, "old1");
  buffer.append(LogLevel::INFO, 0, "old2");

  // After every unlock of the read one new message is appended (new3, new2, new1, new0):
  // - start check, then new3 overwrites old0 -> the read starts with old1
  // - old1 copied, then new2 overwrites old1; old2 copied, then new1 overwrites old2
  // - new3 copied, then new0 is appended; the rest is read as it is
  buffer.appendOnUnlockCount = 4;
  char out[LogBuffer::MIN_READ_SIZE * 2];
  uint64_t next = 0;
  size_t length = buffer.readFrom(0, out, sizeof(out), next);

  EXPECT_EQ(std::string(out, length),
            "[I] 0.000 old1\n[I] 0.000 old2\n[I] 0.000 new3\n[I] 0.000 new2\n[I] 0.000 new1\n[I] 0.000 new0\n");
  EXPECT_EQ(next, 7u);
  EXPECT_FALSE(buffer.locked);
}
