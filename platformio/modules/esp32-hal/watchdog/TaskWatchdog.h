#pragma once

#include <stdint.h>

#include <esp_task_wdt.h>
#include <sdkconfig.h>

// Raises the task watchdog timeout set by the framework (CONFIG_ESP_TASK_WDT_TIMEOUT_S, 5 s in Arduino) at runtime.
// The timeout is global: it applies to the idle tasks and to every subscribed task. The watched idle tasks and
// the panic (restart) behaviour stay as configured in sdkconfig.
// Must be called before any task subscribes, i.e. before the modules' tasks receive their first job.
inline esp_err_t configureTaskWatchdog(uint32_t timeoutMs) {
  uint32_t idleCoreMask = 0;
#if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0
  idleCoreMask |= 1U << 0;
#endif
#if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1
  idleCoreMask |= 1U << 1;
#endif

  esp_task_wdt_config_t config = {};
  config.timeout_ms = timeoutMs;
  config.idle_core_mask = idleCoreMask;
#if CONFIG_ESP_TASK_WDT_PANIC
  config.trigger_panic = true;
#else
  config.trigger_panic = false;
#endif
  return esp_task_wdt_reconfigure(&config);
}

// Subscribes the calling task to the task watchdog for the lifetime of the object. Used around one job of a
// notification driven task, so the task is not watched while it waits for the next job without a timeout.
class TaskWatchdogScope {
public:
  TaskWatchdogScope() : _subscribed(esp_task_wdt_add(nullptr) == ESP_OK) {}
  ~TaskWatchdogScope() {
    if (_subscribed) {
      esp_task_wdt_delete(nullptr);
    }
  }
  TaskWatchdogScope(const TaskWatchdogScope&) = delete;
  TaskWatchdogScope& operator=(const TaskWatchdogScope&) = delete;

  bool isSubscribed() const {
    return _subscribed;
  }

private:
  const bool _subscribed;
};

// Feeds the task watchdog from a subscribed task
inline void feedTaskWatchdog() {
  esp_task_wdt_reset();
}
