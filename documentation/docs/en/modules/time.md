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
  * `rtt`: Lowest round-trip time of the last NTP burst in milliseconds, formatted to 2 decimal places (ms). Updated even if the filter rejected the sample, so noisy periods are visible. Omitted before the first reply and in Built-in mode.
  * `td`: Change of the offset at the last accepted sync compared to the previous accepted value, in milliseconds, formatted to 2 decimal places (ms). It is the sum of clock drift between two syncs and measurement noise. Omitted until the second accepted sync.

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
  * `High Precision`: In addition to the built-in SNTP (which keeps maintaining the system time), a dedicated task with a custom NTPv4 client measures the offset between the server time and the device's monotonic time since boot. It does not set the system time; the offset is used for synchronized audio start. Each sync sends a 5-packet burst and uses the lowest-RTT sample. A sample is accepted only if
    * its RTT is at most 3 ms above the lowest RTT of the last 8 bursts, and
    * its offset differs from the previous accepted one by at most `3 ms + 30 ppm × elapsed time`.

    Otherwise the previous offset stays in use. A real time jump (e.g. the server time stepped) is accepted after 3 consecutive samples agreeing with each other. When switching to a fallback server the offset starts from scratch, as it is a different time reference. Schedule: 10 seconds until 4 accepted syncs and after a rejected sample, 60 seconds afterwards. This assumes a local NTP server; public servers (e.g. `pool.ntp.org`) should not be queried this often. Default on audio player devices.
* **NTP Servers:** Up to **3 NTP servers** can be configured (by IP address or domain name).
  * **Server 1:** Required (default: `pool.ntp.org`).
  * **Server 2 & 3:** Optional fallback servers (default: empty).
  * *Recommendation:* For multi-room synchronized audio playback, it is strongly recommended to configure a shared local network NTP server as the primary server (ideally by IP address).
* **Timezone:** Standard **POSIX TZ string** format (for example, Central European Time: `CET-1CEST,M3.5.0/2,M10.5.0/3`).
* **NTP sync interval (minutes):** Query interval of the built-in SNTP client (system time) in minutes (min `1`, default: **15 minutes**). It does not affect the High Precision sync schedule.
  * For pure sensor nodes, buttons, or controllers, **180 minutes** is typically sufficient.

---

## Web UI Info Page

The **NTP Information** section on the **Device Information** page displays:
* the active sync mode,
* the last successful sync timestamp and countdown to the next sync (in both modes),
* in High Precision mode these refer to the High Precision sync, and the responding server IP (with hostname in parentheses if resolved from DNS), last `RTT`, and last offset change (`td`) are shown as well.
