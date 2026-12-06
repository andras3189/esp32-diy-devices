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
  * `rtt`: Az utolsó NTP burst legjobb mintájának oda-vissza késleltetése ezredmásodpercben, 2 tizedesjegy pontossággal (ms). Akkor is frissül, ha a szűrő a mintát eldobta, így a zajos időszakok láthatók. Első válasz előtt és Built-in módban nem szerepel az üzenetben.
  * `td`: Az utolsó elfogadott szinkron során az offset változása az előző elfogadott értékhez képest, ezredmásodpercben, 2 tizedesjegy pontossággal (ms). Ez a két szinkron közötti óracsúszás és a mérési zaj összege. Az első elfogadott szinkron után még nem szerepel.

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
  * `High Precision`: A beépített SNTP mellett (amely továbbra is a rendszeridőt tartja karban) egy külön task saját NTPv4 klienssel méri a szerveridő és az eszköz bekapcsolás óta eltelt, monoton ideje közötti eltérést (offset). A rendszeridőt nem állítja, az offset a szinkronizált audio indításhoz használt. Szinkrononként 5 mintát kér le, és a legkisebb RTT-jű mintát használja. Egy minta csak akkor fogadható el, ha
    * az RTT-je legfeljebb 3 ms-mal nagyobb az utolsó 8 burst legkisebb RTT-jénél, és
    * az offsetje legfeljebb `3 ms + 30 ppm × eltelt idő` értékkel tér el az előző elfogadottól.

    Ha nem fogadható el, a korábbi offset marad érvényben. Valódi időugrást (pl. a szerver ideje ugrott) 3 egymást követő, egymással egyező minta után fogad el. Szerverváltáskor (tartalék szerverre) az offset nulláról indul, mert az másik időreferencia. Ütemezés: az első 4 elfogadott szinkronig és eldobott minta után 10 másodperc, utána 60 másodperc. Ez helyi NTP szervert feltételez, publikus szervereknél (pl. `pool.ntp.org`) ilyen gyakoriság nem javasolt. Audio lejátszó eszközökön ez az alapértelmezett mód.
* **NTP szerverek:** Legfeljebb **3 NTP szerver** adható meg (IP-cím vagy domain név).
  * **1. szerver:** kötelező (alapértelmezett: `pool.ntp.org`).
  * **2. és 3. szerver:** opcionális tartalék szerverek (alapértelmezett: üres).
  * *Javaslat:* Több eszköz közötti szinkronizált audio lejátszáshoz erősen ajánlott egy közös, lokális hálózati NTP szervert megadni elsődleges szerverként (lehetőleg IP-címmel).
* **Időzóna (Timezone):** Szabványos **POSIX TZ formátumú** időzóna karakterlánc (például Közép-európai idő esetén: `CET-1CEST,M3.5.0/2,M10.5.0/3`).
* **NTP szinkronizálási időköz (perc):** A beépített SNTP kliens (rendszeridő) lekérési gyakorisága percben megadva (min. `1`, alapértelmezett: **15 perc**). A High Precision szinkron ütemezésére nincs hatással.
  * Érzékelőknél, kapcsolóknál vagy egyéb eszközöknél a **180 perc** is megfelelő választás.

---

## Webes Információs oldal

A webes felület **Eszköz Információk** oldalán az **NTP Információk** szekció megjeleníti:
* a kiválasztott szinkronizálási módot,
* az utolsó sikeres szinkron időpontját és a következő szinkronig hátralévő visszaszámlálót (mindkét módban),
* High Precision módban ezek a High Precision szinkronra vonatkoznak, és emellett megjelenik a válaszoló szerver IP-címe (hostnév esetén zárójelben a hostnév is), valamint az utolsó `RTT` és `td` érték.
