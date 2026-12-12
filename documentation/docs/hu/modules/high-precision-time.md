# High Precision Time Modul

A **High Precision Time** modul több eszköz közötti eseményidőzítéshez (pl. szinkronizált audio indításhoz) méri a pontos időt egyetlen, lehetőleg lokális NTP szerverről. A rendszeridőt nem állítja, és teljesen független a [Time](time.md) modul beépített SNTP kliensétől.

Egy külön task saját NTPv4 klienssel méri a szerveridő és az eszköz bekapcsolás óta eltelt, monoton ideje közötti eltérést (offset). Amíg nincs elfogadott mérés, vagy a modul ki van kapcsolva, az audio a rendszeridőt használja.

---

## MQTT Interfész

### Publikációk

#### Telemetria üzenet

* **Topic:** `<topic>/telemetry`
* **JSON Mezők (csak bekapcsolt modulnál):**
  * `rtt`: Az utolsó NTP burst legjobb mintájának oda-vissza késleltetése ezredmásodpercben, 2 tizedesjegy pontossággal (ms). Akkor is frissül, ha a szűrő a mintát eldobta, így a zajos időszakok láthatók. Első válasz előtt nem szerepel az üzenetben.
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

A webes felület **Nagy pontosságú időszinkron** szekciójában. Alapértelmezetten ki van kapcsolva.

* **Nagy pontosságú szinkron bekapcsolva:** a mérést végző task csak bekapcsolt állapotban indul.
* **NTP Szerver (lokális ajánlott):** Bekapcsolt állapotban kötelező. Csak **egy szerver** adható meg: minden eszköznek ugyanahhoz az időreferenciához kell igazodnia, egy tartalék szerver másik referencia lenne. Erősen ajánlott egy közös, lokális hálózati NTP szerver, lehetőleg IP-címmel.

---

## Működés

Szinkrononként 5 mintát kér le, és a legkisebb RTT-jű mintát használja. Egy minta csak akkor fogadható el, ha
* az RTT-je legfeljebb 3 ms-mal nagyobb az utolsó 8 burst legkisebb RTT-jénél, és
* az offsetje legfeljebb `3 ms + 30 ppm × eltelt idő` értékkel tér el az előző elfogadottól.

Ha nem fogadható el, a korábbi offset marad érvényben, akkor is, ha a szerver hosszabb ideig nem elérhető. Valódi időugrást (pl. a szerver ideje ugrott) 3 egymást követő, egymással egyező minta után fogad el. Ütemezés: az első 4 elfogadott szinkronig és eldobott minta után 10 másodperc, utána 60 másodperc. Ha a szerver nem válaszol, 10 másodperc múlva próbálja újra, a 6. egymást követő sikertelen próba után 60 másodpercenként; 2 egymást követő sikertelen próba után a szerver válaszától ismét a 4 gyors szinkron következik. Ez helyi NTP szervert feltételez, publikus szervereknél (pl. `pool.ntp.org`) ilyen gyakoriság nem javasolt.

---

## Webes Információs oldal

A webes felület **Eszköz Információk** oldalán a **Nagy pontosságú időszinkron** szekció kikapcsolt állapotban csak ezt jelzi, bekapcsolva pedig az utolsó elfogadott szinkron időpontját, a következő szinkronig hátralévő időt, a szerver IP-címét (hostnév esetén zárójelben a hostnevet is), valamint az utolsó `RTT` és `td` értéket mutatja.
