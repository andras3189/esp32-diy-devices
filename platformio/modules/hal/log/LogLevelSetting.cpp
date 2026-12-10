#include "log/LogLevelSetting.h"

void LogLevelSetting::load() {
  uint8_t value = MISSING;
  // A namespace that was never written cannot be opened read only
  if (_preferences.begin(NAMESPACE, true)) {
    value = _preferences.getUChar(KEY, MISSING);
    _preferences.end();
  }
  LogLevel level = isValid(value) ? static_cast<LogLevel>(value) : DEFAULT_LEVEL;
  _level.store(level, std::memory_order_relaxed);
}

void LogLevelSetting::set(LogLevel level) {
  _level.store(level, std::memory_order_relaxed);
  if (!_preferences.begin(NAMESPACE, false)) {
    return;
  }
  uint8_t value = static_cast<uint8_t>(level);
  if (_preferences.getUChar(KEY, MISSING) != value) {
    _preferences.putUChar(KEY, value);
  }
  _preferences.end();
}

bool LogLevelSetting::parse(const char* text, LogLevel& level) {
  if (text == nullptr || text[0] < '0' || text[0] > '9' || text[1] != '\0') {
    return false;
  }
  uint8_t value = static_cast<uint8_t>(text[0] - '0');
  if (!isValid(value)) {
    return false;
  }
  level = static_cast<LogLevel>(value);
  return true;
}
