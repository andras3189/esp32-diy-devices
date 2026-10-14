# SHT40 Modul

Az **SHT40** modul a Sensirion nagy pontosságú digitális hőmérséklet- és páratartalom-érzékelőjét kezeli I2C buszon keresztül.

---

## Működés

* **Mérési ciklus:** A modul **5 másodpercenként** végez automatikus mérést a háttérben.
* **Publikálási viselkedés:** A mért adatokat a modul önállóan, automatikusan nem küldi el minden mérés után MQTT-n. A pillanatnyi értékek az eszköz állapotlekérdezésekor vagy periodikus státuszküldésekor kerülnek be a központi `<topic>/status` üzenetbe.

---

## MQTT Interfész

### Publikációk

#### Státusz üzenet

* **Topic:** `<topic>/status`
* **JSON Mezők:**
  * `sht40.temperature`: Mért hőmérséklet Celsius fokban (°C).
  * `sht40.humidity`: Mért relatív páratartalom százalékban (%RH).

**Példa üzenet:**
```json
{
  "sht40": {
    "temperature": 23.62478,
    "humidity": 53.9012
  }
}
```

#### Telemetria üzenet

* **Topic:** `<topic>/telemetry`
* **JSON Mezők:**
  * `sht40_errors`: A sikertelen vagy I2C kommunikációs hibával zárult mérések száma.

**Példa üzenet:**
```json
{
  "sht40_errors": 0
}
```
