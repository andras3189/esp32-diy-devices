# Button Box v1

The **Button Box v1** is an ESP32-based desktop control console with a 16-button matrix, 4 rotary encoders, and a tri-color (Red-Yellow-Green) status indicator LED panel designed for direct home automation control.

---

## Hardware Specification

* **Power Input:** 5V DC, center positive. Recommended power supply: **min. 1A, max. 2A**.
* **Buttons:** 16 physical momentary pushbuttons (arranged in a 4x4 matrix).
* **Rotary Encoders:** 4 incremental rotary encoders.
* **AP Mode / Factory Reset Button:** The button at **Row 1, Column 1** triggers setup and configuration functions (see [Quick start](../how-to/quick-start.md) and [Factory reset](../how-to/factory-reset.md)).

---

## Included Modules

This device includes the following hardware and software modules:

* [Button matrix](../modules/button-matrix.md) (16-button matrix driver)
* [Rotary encoder](../modules/rotary-encoder.md) (4 rotary encoder drivers)
* [RYG status LED](../modules/ryg-status-led.md) (Red / Yellow / Green status LEDs)
* [Time](../modules/time.md) (network time synchronization)
* [WiFi](../modules/wifi.md) (wireless networking)
* [MQTT](../modules/mqtt.md) (telemetry and command interface)
* [Factory reset](../modules/factory-reset.md) (factory restore handling)
* [Settings](../modules/settings.md) (configuration management)
* [General](../modules/general.md) (system telemetry and status supervisor)

---

## Firmware

* **Firmware Binaries:** [Button Box V1 downloads](https://github.com/andras3189/firmware-releases/tree/main/button-box/v1)
* **Changelog & Release Notes:** [Button Box changelog](https://github.com/andras3189/firmware-releases/tree/main/button-box)
* **Update Instructions:** [Firmware update guide](../how-to/firmware-update.md)
