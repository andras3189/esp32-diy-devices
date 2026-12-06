# Modules Overview

The ESP32 firmware features a modular architecture: every smart device model is composed from a combination of these specialized hardware and software components. Each module manages a focused domain and interacts over a unified MQTT interface.

---

## Available Modules

* [**General**](general.md): System supervisor, telemetry aggregation, reset reason monitoring, and software reboot triggers.
* [**Audio**](audio.md): Multi-channel (10 sinks) WAV & MP3 playback from internal flash or remote HTTP/HTTPS streaming with priority handling and prebuffering.
* [**File storage**](file-storage.md): Internal flash memory filesystem management (8MB), remote HTTP upload, file deletion, and directory listing over MQTT.
* [**MQTT**](mqtt.md): Broker connection management, SSL/TLS security, unique and common group subscriptions, and connection error metrics.
* [**RGB LED**](rgb-led.md): Addressable Neopixel LED driver with color/brightness controls and automatic offline network status alerts.
* [**Settings**](settings.md): Built-in asynchronous HTTP webserver for browser-based module and hardware configuration.
* [**SHT40**](sht40.md): Sensirion digital temperature and relative humidity measurements with telemetry error tracking.
* [**Time**](time.md): Network NTP synchronization, POSIX timezone support, and Unix timestamp publishing.
* [**High precision time**](high-precision-time.md): High precision time measurement from a local NTP server for synchronized audio start across multiple devices.
* [**WiFi**](wifi.md): AP setup mode, STA client networking, and boot-time strongest signal mesh connection locking.
* [**Button**](button.md): Momentary pushbutton driver with single-click, double-click, and long-press event detection.
* [**Button matrix**](button-matrix.md): Multiplexed keypad driver (e.g. 16-key console) with a dedicated hardware reboot trigger.
* [**Rotary encoder**](rotary-encoder.md): Quadrature knob decoder with batch rotation tracking and relative delta reporting.
* [**RYG status LED**](ryg-status-led.md): Discrete Red, Yellow, and Green visual status indicators for Wi-Fi, MQTT, and telemetry pulses.
* [**Factory reset**](factory-reset.md): Complete non-volatile memory wipe, default restoration, and monochrome LED blink pattern progress feedback.
