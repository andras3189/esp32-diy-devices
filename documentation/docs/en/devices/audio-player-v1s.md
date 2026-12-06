# Audio Player v1 S

The **Audio Player v1 S** is the cost-effective variant of Audio Player v1, omitting the onboard SHT40 temperature and humidity sensor. In all other functionalities, performance, and features, it is identical to the standard v1 model.

---

## Hardware Specification

* **Power Input:** 5V DC, center positive. Recommended power supply: **2A**.
* **Fuse:** 1.35A or 1.5A 5x20mm glass fuse.
* **Buttons:** 1 physical button (for AP mode, factory reset, and custom actions).

---

## Included Modules

This device includes the following hardware and software modules (excluding the SHT40 sensor):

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

* **Firmware Binaries:** [Audio Player V1 S downloads](https://github.com/andras3189/firmware-releases/tree/main/audio-player/v1s)
* **Changelog & Release Notes:** [Audio Player changelog](https://github.com/andras3189/firmware-releases/tree/main/audio-player)
* **Update Instructions:** [Firmware update guide](../how-to/firmware-update.md)
