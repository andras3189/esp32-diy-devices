# Gomb Mátrix Modul

A **Gomb mátrix** modul több nyomógomb multiplexelt mátrix elrendezésű kezelését látja el (például a Button Box 4x4-es, 16 gombos vezérlőpultján).

---

## Működés

* **Támogatott gesztus:** A mátrix gombjai kizárólag szimpla lenyomást (**single push**) támogatnak.
* **Speciális újraindító gomb (Row 3, Column 3):**  
  A **(3, 3)** koordinátájú gomb (4. sor 4. oszlop a 0-alapú indexelés miatt) fizikai vészkapcsolóként / újraindítóként funkcionál: megnyomása nem küld MQTT üzenetet, hanem **azonnal újraindítja az eszközt**.

---

## MQTT Interfész

### Publikációk

Egy normál mátrixgomb megnyomásakor a modul az alábbi topicra publikál üzenetet:

* **Topic:** `<topic>/button_<row>_<column>`
  * `<row>`: A sor indexe (`0`-alapú indexeléssel: 0, 1, 2, 3).
  * `<column>`: Az oszlop indexe (`0`-alapú indexeléssel: 0, 1, 2, 3).
* **Üzenet (Payload):**
  * `ON`: A gomb lenyomásra került.

* **Példa az 1. sor 2. oszlopában lévő gomb lenyomásakor:**
  * Topic: `<topic>/button_0_1`
  * Payload: `ON`

