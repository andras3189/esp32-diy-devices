# Repository
ESP32 firmware and user documentation of DIY smart home devices.
- `platformio/`: the firmware projects and the shared modules, see its own `CLAUDE.md`.
- `documentation/`: the English and Hungarian user documentation (MkDocs); `copy-site.sh` copies the built site to the
  `../andras3189.github.io` repository.
- The released firmware binaries and release notes are in the `../firmware-releases` repository.
- The home server configuration that uses the devices (OpenHAB, MQTT) is in `../openhab-project`.
