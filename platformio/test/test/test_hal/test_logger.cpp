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
  EXPECT_CALL(logger, log(LogLevel::ERROR, StrEq("code 42: failed")));
  logger.error("code %d: %s", 42, "failed");
}

TEST(LoggerTest, Warn_LogsOnWarnLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::WARN, StrEq("low memory")));
  logger.warn("low memory");
}

TEST(LoggerTest, Info_LogsOnInfoLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("started")));
  logger.info("started");
}

TEST(LoggerTest, Debug_LogsOnDebugLevel) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::DEBUG, StrEq("value 7")));
  logger.debug("value %u", 7u);
}

TEST(LoggerTest, TrailingLineEndings_AreRemoved) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("time: 12:00")));
  logger.info("time: %s", "12:00\r\n\n");
}

TEST(LoggerTest, LineEndingInTheMiddle_IsKept) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("a\nb")));
  logger.info("a\nb");
}

TEST(LoggerTest, OnlyLineEnding_GivesEmptyMessage) {
  MockLogger logger;
  EXPECT_CALL(logger, log(LogLevel::INFO, StrEq("")));
  logger.info("\n");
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

TEST(LoggerTest, GetLevelName_ReturnsLowercaseName) {
  EXPECT_STREQ(Logger::getLevelName(LogLevel::ERROR), "error");
  EXPECT_STREQ(Logger::getLevelName(LogLevel::WARN), "warn");
  EXPECT_STREQ(Logger::getLevelName(LogLevel::INFO), "info");
  EXPECT_STREQ(Logger::getLevelName(LogLevel::DEBUG), "debug");
}
