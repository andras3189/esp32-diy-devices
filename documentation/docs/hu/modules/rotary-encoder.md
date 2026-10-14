# Rotary Encoder Modul

A **Rotary encoder** modul forgójeladók (tekerőgombok) elfordulásának hardveres és szoftveres dekódolását, valamint a forgatási lépések MQTT-n történő továbbítását végzi.

---

## Működés

* **Forgatás követése:** A modul az elfordulási impulzusokat összegzi.
* **Publikálási logika:** A hálózati forgalom kímélése érdekében az MQTT üzenetet nem minden egyes mikro-kattintáskor küldi ki, hanem **a forgatás befejezése után** egyetlen összesített relatív elmozdulásként.

---

## MQTT Interfész

### Publikációk

* **Topic:** `<topic>/rotaryencoder_<index>`
  * `<index>`: A forgójeladó indexe (`0`-tól kezdődően).
* **Üzenet (Payload):** A pozícióváltozás mértéke előjeles egész számként (pozitív érték az óramutató járásával megegyező, negatív az azzal ellentétes irányú forgatást jelent).

* **Példa üzenet 3 lépéses balra (óramutatóval ellentétes) forgatás esetén:** 
  * Topic: `<topic>/rotaryencoder_0`
  * Payload: `-3`

* **Példa üzenet 5 lépéses jobbra forgatás esetén:**
  * Topic: `<topic>/rotaryencoder_1`
  * Payload: `5`

