#pragma once

#include <atomic>

#include "log/Logger.h"
#include "preferences/PreferencesStorage.h"

// The most detailed level stored in the log buffer (shown on the web page; Serial gets every level), saved in the
// preferences. Every logging task reads it, the web page sets it.
class LogLevelSetting {
public:
  static constexpr LogLevel DEFAULT_LEVEL = LogLevel::INFO;

  // set() runs on the web server task: give it a preferences instance that no other task uses
  explicit LogLevelSetting(PreferencesStorage& preferences) : _preferences(preferences) {}

  // Reads the saved level; a missing or invalid one gives DEFAULT_LEVEL
  void load();

  LogLevel get() const {
    return _level.load(std::memory_order_relaxed);
  }

  // Sets the level, and saves it if it differs from the saved one
  void set(LogLevel level);

  // "0" (ERROR) ... "3" (DEBUG); false for anything else, level is then left unchanged
  static bool parse(const char* text, LogLevel& level);

private:
  static constexpr const char* NAMESPACE = "log";
  static constexpr const char* KEY = "level";
  // Not a valid level: a missing key is read as this
  static constexpr uint8_t MISSING = UINT8_MAX;

  static bool isValid(uint8_t value) {
    return value <= static_cast<uint8_t>(LogLevel::DEBUG);
  }

  PreferencesStorage& _preferences;
  // No other data depends on it: relaxed is enough
  std::atomic<LogLevel> _level{DEFAULT_LEVEL};
};
