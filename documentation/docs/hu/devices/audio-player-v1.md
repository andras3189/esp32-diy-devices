# Audio Player v1

Az **Audio Player v1** az Audio Player hardver 5V-os változata, továbbfejlesztett tápellátási áramkörrel, beépített környezetérzékelővel és RGB LED visszajelzéssel.

---

## Hardver specifikáció

* **Árambemenet:** 5V DC, belül pozitív (center positive). Javasolt tápegység: **2A**.
* **Biztosíték:** 1.35A vagy 1.5A 5x20mm üvegbiztosíték.
* **Gombok száma:** 1 fizikai gomb (AP mód és factory reset indításához, valamint egyedi vezérléshez).

---

## Tartalmazott modulok

Az eszköz a következő szoftveres és hardveres modulokat tartalmazza:

* [SHT40](../modules/sht40.md) (hőmérséklet- és páratartalom-érzékelő)
* [Gomb](../modules/gomb.md)
* [Audio](../modules/audio.md) (WAV és MP3 lejátszó 10 sinkkel)
* [RGB LED](../modules/rgb-led.md)
* [Time](../modules/time.md) (hálózati időszinkronizáció)
* [High precision time](../modules/high-precision-time.md) (nagy pontosságú időszinkron több eszközös audio indításhoz)
* [WiFi](../modules/wifi.md) (Wi-Fi kapcsolatkezelő)
* [MQTT](../modules/mqtt.md) (üzenetküldés és parancsvezérlés)
* [Factory reset](../modules/factory-reset.md) (gyári visszaállítás)
* [Settings](../modules/settings.md) (konfigurációkezelés)
* [Filestorage](../modules/file-storage.md) (belső flash tároló)
* [General](../modules/general.md) (általános telemetria és állapotkezelés)

---

## Firmware

* **Firmware binárisok:** [Audio Player V1 letöltések](https://github.com/andras3189/firmware-releases/tree/main/audio-player/v1)
* **Változásnapló (Changelog):** [Audio Player változásnapló](https://github.com/andras3189/firmware-releases/tree/main/audio-player)
* **Frissítési útmutató:** [Firmware frissítés](../how-to/firmware-update.md)
