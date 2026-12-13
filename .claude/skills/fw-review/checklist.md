# Firmware review checklist

The devices run for months without a restart, some of them without MQTT and at other people's homes, so a slow leak or
a rare race is a real bug.

## Memory
- No `String` and no dynamic heap allocation (`new`, `malloc`, `std::vector` growth, `std::string`) on the running path;
  allocation only once at startup.
- Buffer sizes: `snprintf`/`strncpy` truncation and missing null terminator, off-by-one, arrays indexed with values from
  MQTT, HTTP or files without a bounds check.
- Stack: large local buffers, especially in tasks and callbacks with small stacks (`esp_http_server` handlers,
  `esp_timer` callbacks, FreeRTOS tasks), recursion.
- Lifetime: pointers or references to temporaries, buffers reused while still being read (e.g. a payload pointer kept
  after the MQTT callback returns).

## Time and long uptime
- `millis()` comparisons must be overflow safe (`now - start >= interval`, never `now >= start + interval`); 49.7 days
  wrap.
- Counters and uptime that grow without bound use 64 bit (`esp_timer_get_time()`).
- No slowly growing state: queues, lists, retry counters or error counters that are never reset or bounded.

## Concurrency
- State shared between the main loop and other tasks (`esp_http_server` runs in its own task, `esp_timer` callbacks,
  audio tasks, ISRs) needs a mutex, a queue, or a clearly single-writer atomic. Check both sides of the access.
- ISRs: `IRAM_ATTR`, no blocking, no logging, no heap, only `FromISR` FreeRTOS calls.
- No deadlock: lock order, a lock held while calling into another module or while blocking on I/O.

## Blocking and watchdog
- Nothing in the main loop or in a task blocks longer than the watchdog allows: network calls, file operations, long
  loops without a yield, `delay()` in a hot path.
- Timeouts on every network read and connect; behaviour when the server does not answer.

## Networking and failure paths
- The device must work fully without MQTT and without network: no code path waits for a connection that never comes.
- Reconnection after Wi-Fi or MQTT loss, broker restart, DNS failure; no reconnect storm (backoff).
- Every error return is handled: failed file open, failed NVS write, partial HTTP response, invalid `Content-Length`.
- Input validation of MQTT payloads, HTTP form fields and JSON: missing fields, wrong types, negative or out-of-range
  numbers, overlong strings.

## Persistent storage
- NVS and LittleFS are written only when the value changes (flash wear).
- NVS namespace and key names are at most 15 characters.
- Backward compatibility of saved settings: a renamed or removed key, a changed type or a changed unit (bytes to ms)
  must still load from a device that was updated from the previous firmware; defaults for new keys.

## Web interface and security
- HTML output of setting values and device information is escaped.
- New endpoints are behind the web admin authentication when it is enabled, OTA and settings endpoints in particular.
- No secret (passwords, certificates) is echoed back in a page, a log line or an MQTT message.

## Architecture
- Platform independent modules (without the `-esp32` suffix) do not include Arduino or ESP-IDF headers; hardware access
  goes through the `hal` interfaces.
- Headers are included relative to their module root, no `../` across modules.
- Avoid hobby Arduino libraries when a native ESP-IDF or own solution is reasonable.
- Peripherals that a device environment does not have (build flags in `platformio.ini`) are not referenced in its build.
- New user-facing texts are in `modules/i18n` for every language.

## Tests
- Changed platform independent logic has a test in `platformio/test/test/test_<suite>`; a fixed bug has a
  test that would have caught it.
- New tests are deterministic (no real time, no ordering assumptions).
