# Settings Modul

A **Settings** modul egy beépített, aszinkron webszervert futtat az ESP32-n, amely biztosítja a teljes eszköz és az egyes modulok kényelmes böngészős konfigurálását, mentését a belső tárhelyre, valamint a firmware frissítési és factory reset felületek elérését.

---

## Elérés

A webszerver a helyi hálózaton keresztül érhető el az eszköz IP-címének megnyitásával:
```text
http://<ESZKÖZ_IP>
```

---

## Modulbeállítások Hivatkozásai

A konfigurációs felületen megjelenő egyes beállítási mezők részletes leírása a megfelelő modulok dokumentációjában található:

* [**General beállítások**](general.md#beallitasok): Eszköz megjelenített neve, UI nyelve.
* [**Audio beállítások**](audio.md#beallitasok): Fájl és hálózati indítási pufferméretek (prebuffer).
* [**MQTT beállítások**](mqtt.md#beallitasok): Broker elérhetőség, SSL és CA tanúsítványok, topicok, pufferméretek.
* [**Time beállítások**](time.md#beallitasok): NTP időszerverek, POSIX időzóna, szinkronizálási intervallum.
* [**High precision time beállítások**](high-precision-time.md#beallitasok): Nagy pontosságú időszinkron be/ki, NTP szerver.
* [**WiFi beállítások**](wifi.md#beallitasok): Wi-Fi hálózati adatok (SSID, jelszó, Wi-Fi alvó mód).
