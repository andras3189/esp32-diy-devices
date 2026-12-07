#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "MockLogger.h"

using ::testing::_;
using ::testing::Invoke;
using ::testing::StrEq;

TEST(LoggerTest, Error_LogsFormattedMessageOnErrorLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::ERROR, StrEq("code 42: failed\n")));
  logger.error("code %d: %s\n", 42, "failed");
}

TEST(LoggerTest, Warn_LogsOnWarnLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::WARN, StrEq("low memory\n")));
  logger.warn("low memory\n");
}

TEST(LoggerTest, Info_LogsOnInfoLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("started\n")));
  logger.info("started\n");
}

TEST(LoggerTest, Debug_LogsOnDebugLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::DEBUG, StrEq("value 7\n")));
  logger.debug("value %u\n", 7u);
}

TEST(LoggerTest, Printf_LogsOnInfoLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("state: RUNNING\n")));
  logger.printf("state: %s\n", "RUNNING");
}

TEST(LoggerTest, Println_LogsStringWithNewLineOnInfoLevelInOneCall) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("hello\n"))).Times(1);
  logger.println("hello");
}

TEST(LoggerTest, Println_WithoutArgumentLogsNewLine) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("\n")));
  logger.println();
}

TEST(LoggerTest, Println_DoesNotInterpretFormatCharacters) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("100% %s\n")));
  logger.println("100% %s");
}

TEST(LoggerTest, LongMessage_IsTruncatedToMaxMessageSize) {
  MockLogger logger;
  std::string longText(Logger::MAX_MESSAGE_SIZE * 2, 'x');
  std::string logged;
  EXPECT_CALL(logger, log(LogLevel::INFO, _)).WillOnce(Invoke([&logged](LogLevel, const char* message) {
    logged = message;
  }));

  logger.info("%s", longText.c_str());

  EXPECT_EQ(logged.size(), Logger::MAX_MESSAGE_SIZE - 1);
  EXPECT_EQ(logged, longText.substr(0, Logger::MAX_MESSAGE_SIZE - 1));
}

TEST(LoggerTest, GetLevelChar_ReturnsFirstLetterOfLevel) {
  EXPECT_EQ(Logger::getLevelChar(LogLevel::ERROR), 'E');
  EXPECT_EQ(Logger::getLevelChar(LogLevel::WARN), 'W');
  EXPECT_EQ(Logger::getLevelChar(LogLevel::INFO), 'I');
  EXPECT_EQ(Logger::getLevelChar(LogLevel::DEBUG), 'D');
}
