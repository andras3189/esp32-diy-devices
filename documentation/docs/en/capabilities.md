# Capabilities & Limits

This page summarizes the character length limits, allowed value ranges, and default values for all Web UI configuration settings as well as incoming and outgoing MQTT messages across all modules.

---

## 1. Web UI Settings Limits

| Module | Setting | Type | Limit / Allowed Values | Default |
| :--- | :--- | :--- | :--- | :--- |
| **General** | Device Name | Text | Max 64 characters | Device hostname |
| **General** | Language | Selection | `English`, `Magyar` | `English` |
| **Web Admin** | Authentication Enabled | Checkbox | Enabled / Disabled | Disabled |
| **Web Admin** | Administrator Username | Text | Max 64 characters | Empty |
| **Web Admin** | Administrator Password | Password | Max 64 characters | Empty |
| **WiFi** | SSID | Text | 1 – 32 characters (required) | Empty |
| **WiFi** | Password | Password | Max 64 characters | Empty |
| **WiFi** | Wi-Fi Power Saving (Modem Sleep) | Checkbox | Enabled / Disabled | Enabled |
| **MQTT** | MQTT Active | Checkbox | Enabled / Disabled | Disabled |
| **MQTT** | Broker | Text | Max 64 characters | Empty |
| **MQTT** | Port | Number | `1` – `65535` | `1883` |
| **MQTT** | Use SSL | Checkbox | Enabled / Disabled | Disabled |
| **MQTT** | Insecure SSL | Checkbox | Enabled / Disabled | Disabled |
| **MQTT** | Base Topic | Text | Max 64 characters (recommended: max 25) | Empty |
| **MQTT** | Common Base Topic | Text | Max 64 characters (recommended: max 25) | Empty |
| **MQTT** | Client ID | Text | Max 64 characters | Empty |
| **MQTT** | Username | Text | Max 64 characters | Empty |
| **MQTT** | Password | Password | Max 64 characters | Empty |
| **MQTT** | Keep Alive (seconds) | Number | `1` – `65535` | `30` |
| **MQTT** | Buffer Size (bytes) | Number | `1` – `65535` (recommended: `512` – `1024`) | `512` |
| **MQTT** | CA Certificate (PEM) | Text (PEM) | Max 4095 characters | Empty |
| **Time (NTP)** | NTP Server 1 | Text | 1 – 64 characters (required) | `pool.ntp.org` |
| **Time (NTP)** | NTP Server 2 | Text | Max 64 characters (optional) | Empty |
| **Time (NTP)** | NTP Server 3 | Text | Max 64 characters (optional) | Empty |
| **Time (NTP)** | Timezone (POSIX TZ format) | Text | 1 – 64 characters (required) | `CET-1CEST,M3.5.0/2,M10.5.0/3` |
| **Time (NTP)** | NTP Sync Interval (minutes) | Number | Min `1` | `15` |
| **High Precision Time** | High Precision Sync Enabled | Checkbox | Enabled / Disabled (Audio player only) | Disabled |
| **High Precision Time** | NTP Server (local recommended) | Text | Max 64 characters (required when enabled) | Empty |
| **Audio** | File prebuffer (ms) | Number | Min `0` | `500` (PSRAM) / `250` (no PSRAM) |
| **Audio** | URL stream prebuffer (ms) | Number | Min `0` | `2000` (PSRAM) / `500` (no PSRAM) |
| **Log** | Log level | Selection | `Error`, `Warning`, `Info`, `Debug` | `Info` |

---

## 2. MQTT Subscriptions (Commands) Limits

!!! info "MQTT Packet Buffer Limit"
    Every incoming MQTT message (full topic length + payload length combined) must also fit within the configured **MQTT Buffer Size** (default: **512 bytes**).

| Module | Topic | Max Topic Length | Max Payload Length | Payload Format & Field Limits |
| :--- | :--- | :--- | :--- | :--- |
| **General** | `<topic>/command` | Max 99 chars | Max 31 chars | Text: `status_update`, `telemetry_update`, or `restart` |
| **Audio** | `<topic>/command/audio`<br>`<common_topic>/command/audio` | Max 49 chars | Max 31 chars | Text: `stop`, `pause`, or `resume` |
| **Audio** | `<topic>/command/audio/playFile`<br>`<common_topic>/command/audio/playFile` | Max 49 chars | Max 511 chars | JSON:<br>• `path`: max 255 chars (`.wav` or `.mp3`)<br>• `sink`: `0` – `9`<br>• `startAt` *(optional)*: epoch ms (`now` to `now + 15000` ms) |
| **Audio** | `<topic>/command/audio/playHost`<br>`<common_topic>/command/audio/playHost` | Max 49 chars | Max 511 chars | JSON:<br>• `url`: max 255 chars (`.wav` or `.mp3`)<br>• `sink`: `0` – `9`<br>• `startAt` *(optional)*: epoch ms (`now` to `now + 15000` ms) |
| **Audio** | `<topic>/command/audio/volume/<sink>`<br>`<common_topic>/command/audio/volume/<sink>` | Max 49 chars | Max 4 chars | `<sink>`: `0` – `9`<br>Payload: integer `0` – `100` |
| **File Storage** | `<topic>/command/fs`<br>`<common_topic>/command/fs` | Max 63 chars | Max 511 chars | JSON:<br>• `action`: `upload`, `delete`, or `list`<br>• `url`: max 255 chars (file size ≤ free flash space)<br>• `target`: max 62 chars (or 63 with leading `/`) |
| **RGB LED** | `<topic>/command/rgb/rgbLed/o_br` | Max 49 chars | Max 7 chars | Integer: `0` – `255` |
| **RGB LED** | `<topic>/command/rgb/rgbLed/color/<index>` | Max 49 chars | Max 31 chars | `<index>`: `0`+<br>Payload: `r,g,b` where each value is `0` – `255` |

---

## 3. MQTT Publications (Status & Telemetry) Limits

!!! info "MQTT Packet Buffer Limit"
    Every outgoing MQTT message (full topic length + payload length combined) must fit within the configured **MQTT Buffer Size** (default: **512 bytes**). If a message exceeds this size (for example, when listing many files in File Storage), increase the **Buffer Size** in MQTT settings (e.g. to `1024` bytes).

| Module | Topic | Max Topic Length | Max Payload Length | Payload Format & Value Ranges |
| :--- | :--- | :--- | :--- | :--- |
| **MQTT** | `<topic>/online` | Max 49 chars | Max 5 chars | Text (retained): `true` or `false` |
| **General** | `<topic>/status` | Max 99 chars | Max 511 chars | Combined status JSON of all active modules (`esp.lastResetReason`, etc.) |
| **General / All** | `<topic>/telemetry` | Max 99 chars | Max 511 chars | Combined telemetry JSON (every 120s):<br>• `uptime` (ms), `freeheap_percent` (`0`–`100`), `temp_internal` (°C)<br>• `name` (max 64 chars), `mqtt_errors` (`0`+)<br>• `wifi_errors` (`0`+), `rssi` (dBm)<br>• `rtt` (ms, High Precision NTP), `td` (ms, High Precision NTP)<br>• `audio_in_errors` (`0`+), `audio_out_errors` (`0`+)<br>• `sht40_errors` (`0`+) |
| **Audio** | `<topic>/status` | Max 99 chars | Max 255 chars (standalone)<br>Max 511 chars (full status) | JSON (`audio`):<br>• `volume`: array of 10 integers (`0` – `100`)<br>• `playState`, `downloadState`: state string<br>• `bufferUsed`: `0` – `4194304` B (PSRAM) / `0` – `8192` B (no PSRAM)<br>• `paused`: `true` / `false` |
| **File Storage** | `<topic>/status/fs` | Max 99 chars | Max 1023 chars | JSON: `state` (`IDLE`/`RUNNING`), `lastAction`, `lastResult` (`SUCCESS`/`ERROR`/`""`), `remaining` (bytes), `files` (list of `name` and `size`) |
| **RGB LED** | `<topic>/status` | Max 99 chars | Max 255 chars (standalone)<br>Max 511 chars (full status) | JSON (`rgbLed`):<br>• `o_br`: `0` – `255`<br>• `color`: `"r,g,b"` (`0` – `255` each) |
| **SHT40** | `<topic>/status` | Max 99 chars | Max 511 chars | JSON (`sht40`): `temperature` (°C), `humidity` (%RH) |
| **Time** | `<topic>/status` | Max 99 chars | Max 511 chars | JSON (`system`): `unixTimestamp` (epoch ms), `timeZoneOffset` (`3600` or `7200` sec) |
| **Button** | `<topic>/status/button_<index>` | Max 99 chars | Max 14 chars | `<index>`: `0` – `4`<br>Text: `click`, `doubleClick`, or `longPressStart` |
| **Button Matrix** | `<topic>/button_<row>_<column>` | Max 99 chars | Max 2 chars | `<row>`, `<column>`: `0` – `3` (except `3_3` which restarts device)<br>Text: `ON` |
| **Rotary Encoder** | `<topic>/rotaryencoder_<index>` | Max 99 chars | Max 9 chars | `<index>`: `0` – `3`<br>Text: signed integer step count (e.g. `-3`, `5`) |
