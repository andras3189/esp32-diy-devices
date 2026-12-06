# Time Module

The **Time** module maintains synchronized system wall-clock time by querying Network Time Protocol (NTP) servers. Accurate real-time clock synchronization is essential for scheduled automations. The precision needed for multi-device synchronized audio is provided by the separate [High precision time](high-precision-time.md) module.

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

---

## Settings

The Time module is configured in the **NTP Settings** section of the web portal. The ESP-IDF built-in SNTP client always runs and maintains the system time (display, TLS, status messages).

* **NTP Servers:** Up to **3 NTP servers** can be configured (by IP address or domain name).
  * **Server 1:** Required (default: `pool.ntp.org`).
  * **Server 2 & 3:** Optional fallback servers (default: empty).
* **Timezone:** Standard **POSIX TZ string** format (for example, Central European Time: `CET-1CEST,M3.5.0/2,M10.5.0/3`).
* **NTP sync interval (minutes):** Query interval of the built-in SNTP client in minutes (min `1`, default: **15 minutes**). It does not affect the [High precision time](high-precision-time.md) schedule.
  * For pure sensor nodes, buttons, or controllers, **180 minutes** is typically sufficient.

---

## Web UI Info Page

The **NTP Information** section on the **Device Information** page shows the last successful sync of the built-in SNTP and the countdown to the next one.
