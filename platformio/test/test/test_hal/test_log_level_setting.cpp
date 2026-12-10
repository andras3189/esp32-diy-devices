#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "MockPreferencesStorage.h"
#include "log/LogLevelSetting.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrEq;

TEST(LogLevelSettingTest, BeforeLoad_IsInfo) {
  NiceMock<MockPreferencesStorage> preferences;
  LogLevelSetting setting(preferences);
  EXPECT_EQ(setting.get(), LogLevel::INFO);
}

TEST(LogLevelSettingTest, Load_ReadsSavedLevel) {
  NiceMock<MockPreferencesStorage> preferences;
  EXPECT_CALL(preferences, begin(StrEq("log"), true)).WillOnce(Return(true));
  EXPECT_CALL(preferences, getUChar(StrEq("level"), _)).WillOnce(Return(3));
  EXPECT_CALL(preferences, end());
  LogLevelSetting setting(preferences);

  setting.load();

  EXPECT_EQ(setting.get(), LogLevel::DEBUG);
}

TEST(LogLevelSettingTest, Load_MissingKeyGivesInfo) {
  NiceMock<MockPreferencesStorage> preferences;
  ON_CALL(preferences, begin(_, _)).WillByDefault(Return(true));
  ON_CALL(preferences, getUChar(_, _)).WillByDefault([](const char*, uint8_t defaultValue) { return defaultValue; });
  LogLevelSetting setting(preferences);
  setting.set(LogLevel::ERROR);

  setting.load();

  EXPECT_EQ(setting.get(), LogLevel::INFO);
}

TEST(LogLevelSettingTest, Load_InvalidValueGivesInfo) {
  NiceMock<MockPreferencesStorage> preferences;
  ON_CALL(preferences, begin(_, _)).WillByDefault(Return(true));
  ON_CALL(preferences, getUChar(_, _)).WillByDefault(Return(4));
  LogLevelSetting setting(preferences);

  setting.load();

  EXPECT_EQ(setting.get(), LogLevel::INFO);
}

TEST(LogLevelSettingTest, Load_NamespaceNotOpenedGivesInfoWithoutEnd) {
  NiceMock<MockPreferencesStorage> preferences;
  EXPECT_CALL(preferences, begin(StrEq("log"), true)).WillOnce(Return(false));
  EXPECT_CALL(preferences, getUChar(_, _)).Times(0);
  EXPECT_CALL(preferences, end()).Times(0);
  LogLevelSetting setting(preferences);

  setting.load();

  EXPECT_EQ(setting.get(), LogLevel::INFO);
}

TEST(LogLevelSettingTest, Set_SavesChangedLevel) {
  NiceMock<MockPreferencesStorage> preferences;
  EXPECT_CALL(preferences, begin(StrEq("log"), false)).WillOnce(Return(true));
  EXPECT_CALL(preferences, getUChar(StrEq("level"), _)).WillOnce(Return(2));
  EXPECT_CALL(preferences, putUChar(StrEq("level"), 3));
  EXPECT_CALL(preferences, end());
  LogLevelSetting setting(preferences);

  setting.set(LogLevel::DEBUG);

  EXPECT_EQ(setting.get(), LogLevel::DEBUG);
}

TEST(LogLevelSettingTest, Set_SameAsSavedDoesNotWrite) {
  NiceMock<MockPreferencesStorage> preferences;
  ON_CALL(preferences, begin(_, _)).WillByDefault(Return(true));
  ON_CALL(preferences, getUChar(_, _)).WillByDefault(Return(1));
  EXPECT_CALL(preferences, putUChar(_, _)).Times(0);
  LogLevelSetting setting(preferences);

  setting.set(LogLevel::WARN);

  EXPECT_EQ(setting.get(), LogLevel::WARN);
}

TEST(LogLevelSettingTest, Set_NamespaceNotOpenedStillSetsLevel) {
  NiceMock<MockPreferencesStorage> preferences;
  EXPECT_CALL(preferences, begin(_, _)).WillOnce(Return(false));
  EXPECT_CALL(preferences, putUChar(_, _)).Times(0);
  EXPECT_CALL(preferences, end()).Times(0);
  LogLevelSetting setting(preferences);

  setting.set(LogLevel::ERROR);

  EXPECT_EQ(setting.get(), LogLevel::ERROR);
}

TEST(LogLevelSettingTest, Parse_AcceptsEveryLevel) {
  LogLevel level = LogLevel::INFO;
  EXPECT_TRUE(LogLevelSetting::parse("0", level));
  EXPECT_EQ(level, LogLevel::ERROR);
  EXPECT_TRUE(LogLevelSetting::parse("1", level));
  EXPECT_EQ(level, LogLevel::WARN);
  EXPECT_TRUE(LogLevelSetting::parse("2", level));
  EXPECT_EQ(level, LogLevel::INFO);
  EXPECT_TRUE(LogLevelSetting::parse("3", level));
  EXPECT_EQ(level, LogLevel::DEBUG);
}

TEST(LogLevelSettingTest, Parse_RejectsInvalidAndKeepsLevel) {
  for (const char* text : {"", "4", "9", "-1", "02", "a", " 1", "1 "}) {
    LogLevel level = LogLevel::WARN;
    EXPECT_FALSE(LogLevelSetting::parse(text, level)) << '"' << text << '"';
    EXPECT_EQ(level, LogLevel::WARN);
  }
  LogLevel level = LogLevel::WARN;
  EXPECT_FALSE(LogLevelSetting::parse(nullptr, level));
  EXPECT_EQ(level, LogLevel::WARN);
}
