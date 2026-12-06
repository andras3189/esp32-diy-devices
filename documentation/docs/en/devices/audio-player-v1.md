# Audio Player v1

The **Audio Player v1** is the 5V revision of the Audio Player hardware, featuring an improved power supply circuit, onboard environmental sensing, and RGB LED feedback.

---

## Hardware Specification

* **Power Input:** 5V DC, center positive. Recommended power supply: **2A**.
* **Fuse:** 1.35A or 1.5A 5x20mm glass fuse.
* **Buttons:** 1 physical button (for AP mode, factory reset, and custom actions).

---

## Included Modules

This device includes the following hardware and software modules:

* [SHT40](../modules/sht40.md) (temperature & humidity sensor)
* [Button](../modules/button.md)
* [Audio](../modules/audio.md) (WAV & MP3 player with 10 sinks)
* [RGB LED](../modules/rgb-led.md)
* [Time](../modules/time.md) (network time synchronization)
* [High precision time](../modules/high-precision-time.md) (high precision time sync for multi-device audio start)
* [WiFi](../modules/wifi.md) (wireless networking)
* [MQTT](../modules/mqtt.md) (telemetry and command interface)
* [Factory reset](../modules/factory-reset.md) (factory restore handling)
* [Settings](../modules/settings.md) (configuration management)
* [File storage](../modules/file-storage.md) (onboard flash storage)
* [General](../modules/general.md) (system telemetry and status supervisor)

---

## Firmware

* **Firmware Binaries:** [Audio Player V1 downloads](https://github.com/andras3189/firmware-releases/tree/main/audio-player/v1)
* **Changelog & Release Notes:** [Audio Player changelog](https://github.com/andras3189/firmware-releases/tree/main/audio-player)
* **Update Instructions:** [Firmware update guide](../how-to/firmware-update.md)
