# Eszközbeállítások

Az eszközök egy beépített webszervert futtatnak a hardveres és hálózati paraméterek kényelmes konfigurálására.

A beállítófelület a helyi hálózaton keresztül érhető el bármilyen böngészőből:
```text
http://<ESZKÖZ_IP>
```

---

## Modulbeállítások

A beállítások modulárisan épülnek fel, az alábbi hivatkozásokon érhetők el az egyes modulok részletes konfigurációs paraméterei:

* [**General (Általános) beállítások**](../modules/general.md#beallitasok): Eszköz megjelenített neve, kezelőfelület nyelve (angol/magyar).
* [**WiFi beállítások**](../modules/wifi.md#beallitasok): Wi-Fi hálózat neve (SSID), jelszó, Wi-Fi energiatakarékosság.
* [**MQTT beállítások**](../modules/mqtt.md#beallitasok): Broker IP/hosztnév, SSL beállítások és CA tanúsítvány, alap- és közös topicok, puffer méret, életben tartás.
* [**Time (Idő) beállítások**](../modules/time.md#beallitasok): Legfeljebb 3 NTP szerver (a 2. és 3. opcionális), POSIX időzóna sztring, szinkronizálási gyakoriság.
* [**High precision time beállítások**](../modules/high-precision-time.md#beallitasok): Nagy pontosságú időszinkron be/ki, egy (lokális) NTP szerver.
* [**Audio beállítások**](../modules/audio.md#beallitasok): Fájl és hálózati indító puffer (prebuffer) méretei.
* [**Eszköz napló**](../modules/settings.md#eszkoz-naplo): Az eszköz napló oldalának naplózási szintje.
