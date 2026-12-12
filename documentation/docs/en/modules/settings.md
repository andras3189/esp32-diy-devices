# Settings Module

The **Settings** module runs an asynchronous HTTP webserver on the ESP32, providing an intuitive browser interface for configuring device and module settings, saving them to flash storage, and accessing firmware update and factory reset functions.

---

## Access

The web portal is accessible over your local network by navigating to the device IP:
```text
http://<DEVICE_IP>
```

---

## Device Log

The **Log** menu item opens the device log: the latest messages of the firmware, with the uptime of the device for each line. While the page is visible, new lines appear every second.

* **Log level:** The most detailed level kept in the log: `Error`, `Warning`, `Info` or `Debug` (default: `Info`). It is saved and kept after a restart.
* **Stored lines:** The log is kept in memory, the oldest lines are overwritten: about 490 lines on devices with PSRAM (Audio player), about 60 lines without PSRAM (Button box). The log is lost on power loss; a restart is marked in the log with a `--- Device restarted ---` line, overwritten lines not yet shown with `--- N lines missed ---`.
* **Raw log:** `http://<DEVICE_IP>/log/data` returns the stored lines as plain text (with authentication, if enabled).

---

## Module Settings References

Detailed descriptions of specific configuration options can be found in each respective module page:

* [**General Settings**](general.md#settings): Friendly device name, UI language.
* [**Audio Settings**](audio.md#settings): Local file and network streaming prebuffer threshold sizes.
* [**MQTT Settings**](mqtt.md#settings): Broker connectivity, SSL certificates, base and common topics, buffer sizes.
* [**Time Settings**](time.md#settings): NTP servers, POSIX timezone string, synchronization intervals.
* [**High Precision Time Settings**](high-precision-time.md#settings): Enable high precision time sync, NTP server.
* [**WiFi Settings**](wifi.md#settings): Wi-Fi network credentials (SSID, password, Wi-Fi sleep).
