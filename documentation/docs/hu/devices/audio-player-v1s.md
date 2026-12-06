# Audio Player v1 S

Az **Audio Player v1 S** az Audio Player v1 költséghatékonyabb változata, amelyből kihagyásra került a beépített SHT40 hőmérséklet- és páratartalom-érzékelő modul. Minden egyéb funkciójában és képességében megegyezik a standard v1 modellel.

---

## Hardver specifikáció

* **Árambemenet:** 5V DC, belül pozitív (center positive). Javasolt tápegység: **2A**.
* **Biztosíték:** 1.35A vagy 1.5A 5x20mm üvegbiztosíték.
* **Gombok száma:** 1 fizikai gomb (AP mód és factory reset indításához, valamint egyedi vezérléshez).

---

## Tartalmazott modulok

Az eszköz a következő szoftveres és hardveres modulokat tartalmazza (az SHT40 érzékelő kivételével):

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

* **Firmware binárisok:** [Audio Player V1 S letöltések](https://github.com/andras3189/firmware-releases/tree/main/audio-player/v1s)
* **Változásnapló (Changelog):** [Audio Player változásnapló](https://github.com/andras3189/firmware-releases/tree/main/audio-player)
* **Frissítési útmutató:** [Firmware frissítés](../how-to/firmware-update.md)
