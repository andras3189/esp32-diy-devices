# Time Modul

A **Time** modul felelős a pontos rendszeridő fenntartásáért és szinkronizálásáért hálózati NTP (Network Time Protocol) szerverekről. A pontos idő elengedhetetlen az időzített feladatokhoz. A több eszköz közötti szinkronizált audio lejátszáshoz szükséges pontosságot a külön [High precision time](high-precision-time.md) modul biztosítja.

---

## MQTT Interfész

### Publikációk

#### Státusz üzenet

* **Topic:** `<topic>/status`
* **JSON Mezők:**
  * `system.unixTimestamp`: Pillanatnyi Unix epoch időbélyeg ezredmásodpercben (ms).
  * `system.timeZoneOffset`: Időzóna eltolódása az UTC időhöz képest másodpercben (pl. UTC+2 esetén `7200`).

**Példa üzenet:**
```json
{
  "system": {
    "unixTimestamp": 1792009053000,
    "timeZoneOffset": 7200
  }
}
```

---

## Beállítások

A Time modul konfigurációja a webes felület **NTP Beállítások** szekciójában érhető el. Az ESP-IDF beépített SNTP kliense mindig fut, és a rendszeridőt tartja karban (kijelző, TLS, státusz üzenetek).

* **NTP szerverek:** Legfeljebb **3 NTP szerver** adható meg (IP-cím vagy domain név).
  * **1. szerver:** kötelező (alapértelmezett: `pool.ntp.org`).
  * **2. és 3. szerver:** opcionális tartalék szerverek (alapértelmezett: üres).
* **Időzóna (Timezone):** Szabványos **POSIX TZ formátumú** időzóna karakterlánc (például Közép-európai idő esetén: `CET-1CEST,M3.5.0/2,M10.5.0/3`).
* **NTP szinkronizálási időköz (perc):** A beépített SNTP kliens lekérési gyakorisága percben megadva (min. `1`, alapértelmezett: **15 perc**). A [High precision time](high-precision-time.md) modul ütemezésére nincs hatással.
  * Érzékelőknél, kapcsolóknál vagy egyéb eszközöknél a **180 perc** is megfelelő választás.

---

## Webes Információs oldal

A webes felület **Eszköz Információk** oldalán az **NTP Információk** szekció a beépített SNTP utolsó sikeres szinkronjának időpontját és a következő szinkronig hátralévő visszaszámlálót mutatja.
