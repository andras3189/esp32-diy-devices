# Time Modul

A **Time** modul felelős a pontos rendszeridő fenntartásáért és szinkronizálásáért hálózati NTP (Network Time Protocol) szerverekről. A pontos idő elengedhetetlen az időzített feladatokhoz és a több eszköz közötti szinkronizált audio lejátszáshoz.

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

#### Telemetria üzenet

* **Topic:** `<topic>/telemetry`
* **JSON Mezők (csak High Precision módban):**
  * `rtt`: Az utolsó sikeres NTP szinkron legjobb mintájának oda-vissza késleltetése ezredmásodpercben, 2 tizedesjegy pontossággal (ms). Első sikeres szinkron előtt és Built-in módban nem szerepel az üzenetben.
  * `td`: Az utolsó sikeres NTP szinkron során mért óraeltérés (offset) ezredmásodpercben, 2 tizedesjegy pontossággal (ms). Csak akkor kerül publikálásra, ha az óra már a szinkron előtt is érvényes volt (így hidegindításkor az 1970-ről történő ugrás nem jelenik meg).

**Példa üzenet:**
```json
{
  "rtt": 21.50,
  "td": -23.05
}
```

---

## Beállítások

A Time modul konfigurációja a webes felületen érhető el:

* **Szinkronizálási mód (Sync Mode):**
  * `Built-in`: Az ESP-IDF beépített SNTP kliense. Egyszerű eszközökhöz (pl. gombok, vezérlők) alapértelmezett.
  * `High Precision`: Saját NTPv4 kliens, amely szinkrononként 5 mintát kér le és a legkisebb RTT-jű válaszból állítja be az órát, minimalizálva a zajos Wi-Fi okozta aszimmetrikus késleltetési hibákat. Érvényes óra mellett a kiugróan magas RTT-jű (`> 2 × baseline + 20 ms`) méréseket eldobja és 60 másodperc múlva újrapróbálja (3 egymást követő eldobás után alkalmazkodik az új késleltetési szinthez). Audio lejátszó eszközökön ez az alapértelmezett mód.
* **NTP szerverek:** Legfeljebb **3 NTP szerver** adható meg (IP-cím vagy domain név).
  * **1. szerver:** kötelező (alapértelmezett: `pool.ntp.org`).
  * **2. és 3. szerver:** opcionális tartalék szerverek (alapértelmezett: üres).
  * *Javaslat:* Több eszköz közötti szinkronizált audio lejátszáshoz erősen ajánlott egy közös, lokális hálózati NTP szervert megadni elsődleges szerverként (lehetőleg IP-címmel).
* **Időzóna (Timezone):** Szabványos **POSIX TZ formátumú** időzóna karakterlánc (például Közép-európai idő esetén: `CET-1CEST,M3.5.0/2,M10.5.0/3`).
* **NTP szinkronizálási időköz (perc):** Az időlekérés gyakorisága az NTP szerverektől percben megadva (min. `1`, alapértelmezett: **15 perc**).
  * Szinkronizált audio lejátszást végző eszközöknél az ESP32 oszcillátorának csúszása miatt **2–5 perc** a javasolt beállítás.
  * Érzékelőknél, kapcsolóknál vagy egyéb eszközöknél a **180 perc** is megfelelő választás.

---

## Webes Információs oldal

A webes felület **Eszköz Információk** oldalán az **NTP Információk** szekció megjeleníti:
* a kiválasztott szinkronizálási módot,
* az utolsó sikeres szinkron időpontját és a következő szinkronig hátralévő visszaszámlálót (mindkét módban),
* High Precision módban emellett a válaszoló szerver IP-címét (hostnév esetén zárójelben a hostnevet is), az utolsó `RTT` és `td` értéket.
