#pragma once

struct HighPrecisionTimeConfig {
  bool enabled = false;
  // Single server: every device must follow the same time reference, a fallback server would be a different one
  char server[65] = "";
};
