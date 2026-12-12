# Firmware Update

The device firmware can be easily updated over the local network through its built-in web portal by uploading a new binary (`.bin`) file.

Official firmware binaries and release notes (changelog) for all hardware variants are available in the [**Firmware Releases GitHub repository**](https://github.com/andras3189/firmware-releases).

---

## Update Procedure

1. Download the firmware binary (`.bin`) matching your exact hardware model (you can check your device model on the web portal under **Device Info**) from the [Firmware Releases repository](https://github.com/andras3189/firmware-releases).
2. Open the device web portal in your browser:  
   `http://<DEVICE_IP>`
3. Select the **Firmware update** menu item.
4. Select and upload the downloaded firmware binary (`.bin` format).
5. Wait for the upload and flashing process to complete.
6. Once flashing completes, the device will automatically reboot running the new firmware.

---

## Automatic Rollback

The new firmware becomes permanent only after it has run for **60 seconds** with a working web portal. If the device restarts before that (crash, freeze, power loss), it boots the **previous firmware** again.

* Do not unplug the device in the first minute after an update.
* If the device runs the previous version after an update (check the version under **Device Info**), the new firmware did not start properly: try the update again, and if it happens again, report it with the device model and firmware version.
* Restarts started from the web portal (saving the settings, **Restart Device**, **Factory Reset**, a new firmware update) and by the MQTT `restart` command keep the running firmware. Other restarts in the first minute (e.g. the [restart key](../modules/button-matrix.md) of the Button box) boot the previous firmware.
