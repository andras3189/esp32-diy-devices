# Button Module

The **Button** module handles debouncing, gesture recognition, and event publishing for directly connected physical momentary pushbuttons.

---

## Supported Gestures

* The module recognizes three distinct user interaction gestures:
  * **Single Click (`click`):** A standard, short press.
  * **Double Click (`doubleClick`):** Two consecutive presses in rapid succession.
  * **Long Press (`longPressStart`):** Continuous press held beyond the long-press threshold duration.

---

## MQTT Interface

### Publications

When a button gesture is detected, the event is immediately published:

* **Topic:** `<topic>/status/button_<index>`
  * `<index>`: Button index (starting from `0`).
* **Payload Options:**
  * `click`
  * `doubleClick`
  * `longPressStart`

* **Example Payload for single click on button 0:**
  * Topic: `<topic>/status/button_0`
  * Payload: `click`
