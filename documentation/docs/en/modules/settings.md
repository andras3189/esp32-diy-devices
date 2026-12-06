# Settings Module

The **Settings** module runs an asynchronous HTTP webserver on the ESP32, providing an intuitive browser interface for configuring device and module settings, saving them to flash storage, and accessing firmware update and factory reset functions.

---

## Access

The web portal is accessible over your local network by navigating to the device IP:
```text
http://<DEVICE_IP>
```

---

## Module Settings References

Detailed descriptions of specific configuration options can be found in each respective module page:

* [**General Settings**](general.md#settings): Friendly device name, UI language.
* [**Audio Settings**](audio.md#settings): Local file and network streaming prebuffer threshold sizes.
* [**MQTT Settings**](mqtt.md#settings): Broker connectivity, SSL certificates, base and common topics, buffer sizes.
* [**Time Settings**](time.md#settings): NTP servers, POSIX timezone string, synchronization intervals.
* [**High Precision Time Settings**](high-precision-time.md#settings): Enable high precision time sync, NTP server.
* [**WiFi Settings**](wifi.md#settings): Wi-Fi network credentials (SSID, password, Wi-Fi sleep).
