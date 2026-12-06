# Modulok Áttekintése

Az ESP32 firmware moduláris felépítésű: minden eszköz az alábbi specializált hardver- és szoftvermodulok kombinációjából épül fel. Az egyes modulok önálló feladatkört látnak el, és egységes MQTT interfészen keresztül kommunikálnak.

---

## Elérhető Modulok

* [**General**](general.md): Rendszerfelügyelet, állapotküldés, telemetria gyűjtés és eszköz újraindítás.
* [**Audio**](audio.md): Többcsatornás (10 sink) WAV és MP3 audio lejátszás flash memóriából vagy hálózati URL-ről, prioritáskezeléssel és puffereléssel.
* [**File storage**](file-storage.md): Belső flash tárhely kezelése (8MB), fájlok távoli feltöltése, törlése és listázása MQTT-n keresztül.
* [**MQTT**](mqtt.md): Broker kapcsolatkezelés, SSL/TLS titkosítás, egyedi és közös topic előfizetések, telemetria hibakövetés.
* [**RGB LED**](rgb-led.md): Címezhető Neopixel LED vezérlés, szín- és fényerőállítás, valamint offline hálózati állapotjelzés.
* [**Settings**](settings.md): Beépített aszinkron webszerver a modulok és eszközök böngészős konfigurálásához.
* [**SHT40**](sht40.md): Sensirion digitális hőmérséklet- és relatív páratartalom-érzékelő mérései és hibakövetése.
* [**Time**](time.md): Hálózati NTP időszinkronizáció, POSIX időzónakezelés és Unix időbélyeg publikálás.
* [**High precision time**](high-precision-time.md): Nagy pontosságú időmérés egy lokális NTP szerverről több eszköz közötti szinkronizált audio indításhoz.
* [**WiFi**](wifi.md): AP (konfigurációs) és STA (kliens) módok kezelése, mesh hálózati jelerősség alapú csatlakozás.
* [**Gomb**](gomb.md): Nyomógombok kezelése szimpla, dupla és hosszú gombnyomás eseményekkel.
* [**Gomb mátrix**](gomb-matrix.md): Multiplexelt gombmátrixok kezelése (pl. 16 gombos felületen) és hardveres vészkapcsoló újraindítás.
* [**Rotary encoder**](rotary-encoder.md): Forgójeladók elfordulási lépéseinek összegzése és relatív pozícióváltozás publikálása.
* [**RYG status LED**](ryg-status-led.md): Háromszínű (piros-sárga-zöld) hardveres állapotjelzés (Wi-Fi, MQTT és üzenetküldés).
* [**Factory reset**](factory-reset.md): Flash memória törlése, gyári állapot visszaállítása, hardveres LED villogási minták.
