#pragma once

#include <ArduinoJson.h>
#include <esp_system.h>

#include "collector/StatusCollector.h"

class GeneralStatusCollector : public StatusCollector {

public:
  GeneralStatusCollector();
  explicit GeneralStatusCollector(esp_reset_reason_t resetReason);

  void setResetReason(esp_reset_reason_t resetReason);
  void getStatus(JsonDocument& doc) override;

private:
  esp_reset_reason_t _resetReason;
  static const char* resetReasonToStr(esp_reset_reason_t reason);
};
