# Settings Modul

A **Settings** modul egy beépített, aszinkron webszervert futtat az ESP32-n, amely biztosítja a teljes eszköz és az egyes modulok kényelmes böngészős konfigurálását, mentését a belső tárhelyre, valamint a firmware frissítési és factory reset felületek elérését.

---

## Elérés

A webszerver a helyi hálózaton keresztül érhető el az eszköz IP-címének megnyitásával:
```text
http://<ESZKÖZ_IP>
```

---

## Eszköz napló

A **Napló** menüpont megnyitja az eszköz naplóját: a firmware legutóbbi üzeneteit, soronként az eszköz bekapcsolás óta eltelt idejével. Amíg az oldal látható, az új sorok másodpercenként megjelennek.

* **Naplózási szint:** A naplóban megtartott legrészletesebb szint: `Hiba`, `Figyelmeztetés`, `Információ` vagy `Debug` (alapértelmezett: `Információ`). A beállítás mentődik, újraindítás után is megmarad.
* **Tárolt sorok:** A napló a memóriában van, a legrégebbi sorok felülíródnak: PSRAM-mal rendelkező eszközön (Audio player) kb. 490 sor, PSRAM nélkül (Button box) kb. 60 sor. Áramtalanításkor a napló elvész; az újraindulást a `--- Az eszköz újraindult ---` sor, a megjelenítés előtt felülírt sorokat a `--- N sor kimaradt ---` sor jelzi.
* **Nyers napló:** A `http://<ESZKÖZ_IP>/log/data` címen a tárolt sorok sima szövegként érhetők el (bekapcsolt hitelesítés esetén azzal).

---

## Modulbeállítások Hivatkozásai

A konfigurációs felületen megjelenő egyes beállítási mezők részletes leírása a megfelelő modulok dokumentációjában található:

* [**General beállítások**](general.md#beallitasok): Eszköz megjelenített neve, UI nyelve.
* [**Audio beállítások**](audio.md#beallitasok): Fájl és hálózati indítási pufferméretek (prebuffer).
* [**MQTT beállítások**](mqtt.md#beallitasok): Broker elérhetőség, SSL és CA tanúsítványok, topicok, pufferméretek.
* [**Time beállítások**](time.md#beallitasok): NTP időszerverek, POSIX időzóna, szinkronizálási intervallum.
* [**High precision time beállítások**](high-precision-time.md#beallitasok): Nagy pontosságú időszinkron be/ki, NTP szerver.
* [**WiFi beállítások**](wifi.md#beallitasok): Wi-Fi hálózati adatok (SSID, jelszó, Wi-Fi energiatakarékosság).
