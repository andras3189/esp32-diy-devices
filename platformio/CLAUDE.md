# ESP32 firmware
- DIY devices built with quality in mind; some are given to other people to run with their own home automation setup.
- The firmware must be stable: devices run continuously, sometimes for months without a restart.
- Controlled over MQTT from home automation systems like OpenHAB, and from the device's own settings web page.
- Each device has its own PlatformIO environment, so the peripherals are chosen at build time.
- Never run `pio` or `platformio` commands (nor search for/invoke the `pio` binary): the user builds and flashes.
- Avoid hobby Arduino libraries when not needed; many of them are outdated.

# Modules
- Shared modules live in `modules/<module-name>` and are symlinked into each project's `lib/<module-name>` directory.
- You don't have to ask permission to read the `modules` folder.
- Platform independent code goes into the modules without the `-esp32` suffix (with `hal` interfaces), so it can be
  unit tested natively; ESP32 specific code goes into `esp32-hal` and the `*-esp32` modules.

# Tests
- Native googletest suites: `test/test/test_<suite>`, the tested modules are symlinked into `test/lib`.
- Run them with `test/run-native.sh [suite...]` (g++ with sanitizers, no PlatformIO), e.g. `test/run-native.sh hal`.
