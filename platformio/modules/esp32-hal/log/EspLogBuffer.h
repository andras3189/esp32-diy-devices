#pragma once

#include "log/LogBuffer.h"
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>

// LogBuffer with a portMUX lock and its storage allocated once: in PSRAM on boards with PSRAM (BOARD_HAS_PSRAM,
// set at build time like in EspRingBuffer), otherwise a smaller one in internal RAM
class EspLogBuffer : public LogBuffer {
public:
#ifdef BOARD_HAS_PSRAM
  // ~491 lines
  static constexpr size_t STORAGE_SIZE = 128 * 1024;
  static constexpr uint32_t STORAGE_CAPS = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  static constexpr const char* STORAGE_NAME = "PSRAM";
#else
  // ~61 lines
  static constexpr size_t STORAGE_SIZE = 16 * 1024;
  static constexpr uint32_t STORAGE_CAPS = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  static constexpr const char* STORAGE_NAME = "internal RAM";
#endif

  ~EspLogBuffer() override {
    init(nullptr, 0);
    heap_caps_free(_storage);
  }

  // Allocates the storage; call it once, at the start of setup(). Until then (or if the allocation fails) nothing is
  // stored. Returns false if the allocation failed.
  bool begin() {
    if (_storage == nullptr) {
      _storage = static_cast<uint8_t*>(heap_caps_malloc(STORAGE_SIZE, STORAGE_CAPS));
      if (_storage == nullptr) {
        return false;
      }
      init(_storage, STORAGE_SIZE);
    }
    return true;
  }

protected:
  // Critical section: held only for copying one slot, so the audio task and the interrupts wait very little
  void lock() override {
    portENTER_CRITICAL(&_mux);
  }

  void unlock() override {
    portEXIT_CRITICAL(&_mux);
  }

private:
  portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
  uint8_t* _storage = nullptr;
};
