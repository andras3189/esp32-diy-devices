# Time Module

The **Time** module maintains synchronized system wall-clock time by querying Network Time Protocol (NTP) servers. Accurate real-time clock synchronization is essential for scheduled automations and multi-room audio synchronization.

---

## MQTT Interface

### Publications

#### Status Message

* **Topic:** `<topic>/status`
* **JSON Fields:**
  * `system.unixTimestamp`: Current Unix epoch timestamp in milliseconds (ms).
  * `system.timeZoneOffset`: Timezone offset relative to UTC in seconds (e.g. `7200` for UTC+2).

**Example Payload:**
```json
{
  "system": {
    "unixTimestamp": 1792009053000,
    "timeZoneOffset": 7200
  }
}
```

#### Telemetry Message

* **Topic:** `<topic>/telemetry`
* **JSON Fields (High Precision mode only):**
  * `rtt`: Lowest round-trip time from the last successful NTP sync burst in milliseconds, formatted to 2 decimal places (ms). Omitted before the first successful sync and in Built-in mode.
  * `td`: Clock offset applied during the last successful NTP sync in milliseconds, formatted to 2 decimal places (ms). Published only when the system clock was already valid prior to the sync (so the initial 1970-to-present jump on cold boot is omitted).

**Example Payload:**
```json
{
  "rtt": 21.50,
  "td": -23.05
}
```

---

## Settings

Configurable parameters in the web portal:

* **Sync Mode:**
  * `Built-in`: Uses the ESP-IDF built-in SNTP client. Default on simple devices (e.g. buttons, controllers).
  * `High Precision`: Custom NTPv4 client that sends a 5-packet burst per sync and applies the offset from the lowest-RTT reply to filter out asymmetric Wi-Fi queuing delays. Once the clock is valid, bursts with an outlier RTT (`> 2 × baseline + 20 ms`) are skipped and retried after 60 seconds (adapting after 3 consecutive skips if latency permanently changes). Default on audio player devices.
* **NTP Servers:** Up to **3 NTP servers** can be configured (by IP address or domain name).
  * **Server 1:** Required (default: `pool.ntp.org`).
  * **Server 2 & 3:** Optional fallback servers (default: empty).
  * *Recommendation:* For multi-room synchronized audio playback, it is strongly recommended to configure a shared local network NTP server as the primary server (ideally by IP address).
* **Timezone:** Standard **POSIX TZ string** format (for example, Central European Time: `CET-1CEST,M3.5.0/2,M10.5.0/3`).
* **NTP sync interval (minutes):** Frequency of time synchronization queries to the NTP servers in minutes (min `1`, default: **15 minutes**).
  * For synchronized audio playback nodes, **2–5 minutes** is recommended to keep crystal drift well within tight sync bounds.
  * For pure sensor nodes, buttons, or controllers, **180 minutes** is typically sufficient.

---

## Web UI Info Page

The **NTP Information** section on the **Device Information** page displays:
* the active sync mode,
* the last successful sync timestamp and countdown to the next sync (in both modes),
* and in High Precision mode, the responding server IP (with hostname in parentheses if resolved from DNS), last `RTT`, and last time offset (`td`).
