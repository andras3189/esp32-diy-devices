# ESP32 DIY Devices

Firmware and user documentation of DIY ESP32 smart home devices. The devices are built to run continuously for months
without a restart, are controlled over MQTT from home automation systems (e.g. OpenHAB, Home Assistant) and are
configured from their own web page.

## Devices

| Device | Hardware variants | Firmware project | Features |
| :--- | :--- | :--- | :--- |
| **Audio Player** | v0, v1, v1 S | [`platformio/audio-player`](platformio/audio-player) | Plays streams and stored files, synchronized start on several devices, clock display, temperature and humidity sensor, RGB LED |
| **Button Box** | v1 | [`platformio/button-box`](platformio/button-box) | Control desk with 16 buttons, 4 rotary encoders and status LEDs |

- **Documentation:** [English](https://andras3189.github.io/v1/en/), [Magyar](https://andras3189.github.io/v1/hu/)
- **Firmware binaries and release notes:** [firmware-releases](https://github.com/andras3189/firmware-releases)

## Repository structure

```
platformio/
  audio-player/          Audio Player firmware
  button-box/            Button Box firmware
  modules/               shared modules, symlinked into each project's lib/
  test/                  native unit tests of the platform independent modules
  *.sh                   build and release scripts
documentation/           user documentation (MkDocs, English and Hungarian)
```

Platform independent code lives in the modules without the `-esp32` suffix, behind `hal` interfaces, so it can be unit
tested on the host. ESP32 specific code is in `esp32-hal` and the `*-esp32` modules.

## Building

The firmware is built with [PlatformIO](https://platformio.org/). Every hardware variant has its own environment in the
project's `platformio.ini`, for example:

```
pio run -d platformio/audio-player -e esp32_s3_pcb
```

`platformio/build.sh <project|all>` builds every release environment. A built firmware can be installed from the device's
web page (`/update`) or over USB.

## Tests

```
platformio/test/run-native.sh [suite...]
```

Builds and runs the googletest suites with g++ and the address and undefined behavior sanitizers, without PlatformIO. The
dependencies (googletest, ArduinoJson) are downloaded by PlatformIO into `platformio/test/.pio/libdeps/native` (run
`pio test` once in `platformio/test`).

## Documentation

`documentation/build.sh` builds the English and Hungarian site, `serve-en.sh` and `serve-hu.sh` serve them locally.

## AI guidelines

- The user documentation, the release notes and the unit tests are allowed to be written with AI.
- In the firmware code every decision must be made by a human. AI may be used only as a tool.

## License

This repository is licensed under the [MIT License](LICENSE). `platformio/modules/minimp3` is
[minimp3](https://github.com/lieff/minimp3), dedicated to the public domain (CC0).

The libraries listed in the `platformio.ini` files are downloaded at build time and keep their own licenses. The Audio
Player firmware uses [SevenSegmentTM1637](https://github.com/bremme/arduino-tm1637), licensed under the GPL-2.0, so the
Audio Player binaries are covered by the GPL-2.0 as well. Their complete source is this repository and the libraries
listed in `platformio/audio-player/platformio.ini`.
