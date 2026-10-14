# Gomb Modul

A **Gomb** modul közvetlenül csatlakoztatott fizikai nyomógombok (push button) eseményeinek szoftveres kezelését, prellmentesítését és MQTT állapotközlését végzi.

---

## Támogatott Események

* A modul képes megkülönböztetni a különböző kezelői gesztusokat:
  * **Szimpla gombnyomás (`click`):** Rövid, egyszeri megnyomás.
  * **Dupla gombnyomás (`doubleClick`):** Két gyors egymás utáni megnyomás.
  * **Hosszú gombnyomás (`longPressStart`):** Folyamatos nyomva tartás esetén a meghatározott időtartam elérésekor kiváltott esemény.

---

## MQTT Interfész

### Publikációk

A gomb megnyomásakor a modul azonnal publikálja az észlelt gesztust:

* **Topic:** `<topic>/status/button_<index>`
  * `<index>`: A gomb sorszáma (`0`-tól kezdődően).
* **Üzenet lehetőségek:**
  * `click`
  * `doubleClick`
  * `longPressStart`

* **Példa üzenet a 0-s gomb szimpla lenyomásakor:**
  * Topic: `<topic>/status/button_0`
  * Payload: `click`
