# Button Matrix Module

The **Button matrix** module scans and manages multiplexed pushbutton arrays (such as the 4x4 matrix on the Button Box v1).

---

## Operating Behavior

* **Supported Gesture:** Matrix buttons support **single push** detection only.
* **Special Hardware Reboot Button (Row 3, Column 3):**  
  The key at coordinates **(3, 3)** (Row 4, Column 4 with 0-based indexing) functions as a dedicated physical reset trigger. Pressing this button sends no MQTT messages and **immediately reboots the device**.

---

## MQTT Interface

### Publications

When a standard matrix key is pressed, an event is published:

* **Topic:** `<topic>/button_<row>_<column>`
  * `<row>`: Row index (`0`-based: 0, 1, 2, 3).
  * `<column>`: Column index (`0`-based: 0, 1, 2, 3).
* **Payload:**
  * `ON`: The button was pressed.

* **Example Payload for button at Row 0, Column 1:**
  * Topic: `<topic>/button_0_1`
  * Payload: `ON`

