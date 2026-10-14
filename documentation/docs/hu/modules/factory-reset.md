# Factory Reset Modul

A **Factory reset** modul az eszköz gyári állapotának visszaállításáért felelős. Végrehajtásakor a rendszer teljes törlést hajt végre a nem-felejtő memórián.

---

## Működés és Hatások

* **Mit töröl:** A gyári visszaállítás törli az összes tárolt beállítást (Wi-Fi adatok, MQTT konfigurációk, egyedi beállítások), valamint a belső flash tárolóra feltöltött összes felhasználói fájlt.
* **Mit őriz meg:** A korábban telepített firmware frissítések **megmaradnak** (az eszköz nem áll vissza a legelső gyári verziójú binárisra, csak a konfigurációs állapot törlődik).

---

## Végrehajtási Módok

A gyári visszaállítás kétféleképpen indítható el:
1. **Manuálisan:** Bekapcsoláskor a fizikai gomb nyomva tartásával (>10 másodperc).
2. **Szoftveresen:** A webes konfigurációs felület Factory reset menüpontjából.

A részletes, lépésről lépésre követhető folyamatot a [Factory Reset útmutató](../how-to/factory-reset.md) tartalmazza.

---

## LED Visszajelzés Manuális Végrehajtáskor

Manuális indításkor – az áramellátás visszadugása és a gomb nyomva tartása közben – az eszköz hardverétől függően egy beépített egyszínű visszajelző LED jelzi a folyamatot:

* Másodpercenként egyszer villan **0.1 másodpercre**.
* Majd **100 ms-onként 5 alkalommal** villan **0.1 másodpercre**.
* Végül **1 másodpercig folyamatosan világít**. Ekkor a gyári visszaállítás sikeresen befejeződött, a gomb elengedhető.

!!! warning "RGB LED visszajelzés hiánya"
    Az intelligens [RGB LED modul](rgb-led.md) a factory reset folyamata alatt nem ad fényjelzést, mivel az indítási fázis korai szakaszában a komplex perifériák még nincsenek inicializálva.

---

## Újrakonfigurálás

A gyári visszaállítás befejezését követően az eszköz újraindul AP módban. Az újbóli beüzemelés lépéseit a [Quick Start útmutató](../how-to/quick-start.md) írja le.
