#include "GeneralStatusCollector.h"

GeneralStatusCollector::GeneralStatusCollector() : _resetReason(ESP_RST_UNKNOWN) {}

GeneralStatusCollector::GeneralStatusCollector(esp_reset_reason_t resetReason) : _resetReason(resetReason) {}

void GeneralStatusCollector::setResetReason(esp_reset_reason_t resetReason) {
  _resetReason = resetReason;
}

void GeneralStatusCollector::getStatus(JsonDocument& doc) {
  doc["esp"]["lastResetReason"] = resetReasonToStr(_resetReason);
}

const char* GeneralStatusCollector::resetReasonToStr(esp_reset_reason_t reason) {
  switch (reason) {
  case ESP_RST_POWERON:
    return "POWERON";
  case ESP_RST_SW:
    return "SOFTWARE";
  case ESP_RST_PANIC:
    return "PANIC";
  case ESP_RST_INT_WDT:
    return "INT_WDT";
  case ESP_RST_TASK_WDT:
    return "TASK_WDT";
  case ESP_RST_WDT:
    return "WDT";
  case ESP_RST_DEEPSLEEP:
    return "DEEPSLEEP";
  case ESP_RST_BROWNOUT:
    return "BROWNOUT";
  case ESP_RST_SDIO:
    return "SDIO";
  default:
    return "UNKNOWN";
  }
}
