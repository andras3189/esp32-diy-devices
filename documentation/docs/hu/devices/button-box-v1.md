# Button Box v1

A **Button Box v1** egy ESP32-alapú fizikai vezérlőpult 16 gombos mátrixszal, 4 rotary encoderrel és háromszínű (piros-sárga-zöld) státusz LED jelzéssel, amellyel otthoni okoseszközök és automatizálások közvetlenül irányíthatók.

---

## Hardver specifikáció

* **Árambemenet:** 5V DC, belül pozitív (center positive). Javasolt tápegység: **min. 1A, max. 2A**.
* **Gombok száma:** 16 fizikai nyomógomb (4x4-es mátrix elrendezésben).
* **Rotary encoderek száma:** 4 forgójeladó (tekerőgomb).
* **AP mód / Factory reset gomb:** Az **1. sor 1. oszlop** gombja szolgál a beállítási funkciók aktiválására (lásd: [Quick start](../how-to/quick-start.md) és [Factory reset](../how-to/factory-reset.md)).

---

## Tartalmazott modulok

Az eszköz a következő hardver- és szoftvermodulokat tartalmazza:

* [Gomb mátrix](../modules/gomb-matrix.md) (16 gomb kezelése)
* [Rotary encoder](../modules/rotary-encoder.md) (4 forgójeladó kezelése)
* [RYG status led](../modules/ryg-status-led.md) (Piros / Sárga / Zöld állapotjelző LED-ek)
* [Time](../modules/time.md) (hálózati időszinkronizáció)
* [WiFi](../modules/wifi.md) (Wi-Fi kapcsolatkezelő)
* [MQTT](../modules/mqtt.md) (állapotközlés és parancsok küldése/fogadása)
* [Factory reset](../modules/factory-reset.md) (gyári visszaállítás)
* [Settings](../modules/settings.md) (konfigurációkezelés)
* [General](../modules/general.md) (általános telemetria és állapotkezelés)
