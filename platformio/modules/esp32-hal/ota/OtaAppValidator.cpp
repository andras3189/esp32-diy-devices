#include "ota/OtaAppValidator.h"

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>

namespace {

bool getRunningAppState(esp_ota_img_states_t& outState) {
  const esp_partition_t* running = esp_ota_get_running_partition();
  return running != nullptr && esp_ota_get_state_partition(running, &outState) == ESP_OK;
}

const char* stateName(esp_ota_img_states_t state) {
  switch (state) {
  case ESP_OTA_IMG_NEW:
    return "new";
  case ESP_OTA_IMG_PENDING_VERIFY:
    return "pending verify";
  case ESP_OTA_IMG_VALID:
    return "valid";
  case ESP_OTA_IMG_INVALID:
    return "invalid";
  case ESP_OTA_IMG_ABORTED:
    return "aborted";
  case ESP_OTA_IMG_UNDEFINED:
  default:
    return "undefined";
  }
}

} // namespace

bool markRunningAppValid(Logger& logger) {
  esp_ota_img_states_t state;
  if (!getRunningAppState(state) || state != ESP_OTA_IMG_PENDING_VERIFY) {
    return true;
  }
  esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
  if (err != ESP_OK) {
    logger.error("OTA: marking firmware valid failed: %s\n", esp_err_to_name(err));
    return false;
  }
  logger.info("OTA: firmware marked valid, rollback cancelled\n");
  return true;
}

void OtaAppValidator::setup() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (running == nullptr || esp_ota_get_state_partition(running, &state) != ESP_OK) {
    _pendingVerify = false;
    _logger.info("OTA: running firmware has no OTA state (serial flash), rollback not applicable\n");
    return;
  }
  _pendingVerify = state == ESP_OTA_IMG_PENDING_VERIFY;
  _logger.info("OTA: running partition %s, state: %s\n", running->label, stateName(state));
}

void OtaAppValidator::loop(bool isHealthy) {
  if (!_pendingVerify || !isHealthy) {
    return;
  }
  if (esp_timer_get_time() < static_cast<int64_t>(_healthyUptimeMs) * 1000LL) {
    return;
  }
  // One attempt only: a failure is logged, retrying it from every loop iteration would flood the log
  _pendingVerify = false;
  markRunningAppValid(_logger);
}
