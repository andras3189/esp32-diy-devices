# High Precision Time Module

The **High Precision Time** module measures precise time from a single, preferably local NTP server for scheduling events across multiple devices (e.g. synchronized audio start). It does not set the system time and is fully independent of the built-in SNTP client of the [Time](time.md) module.

A dedicated task with a custom NTPv4 client measures the offset between the server time and the device's monotonic time since boot. Until the first accepted measurement, or when the module is disabled, audio uses the system time.

---

## MQTT Interface

### Publications

#### Telemetry Message

* **Topic:** `<topic>/telemetry`
* **JSON Fields (only when enabled):**
  * `rtt`: Lowest round-trip time of the last NTP burst in milliseconds, formatted to 2 decimal places (ms). Updated even if the filter rejected the sample, so noisy periods are visible. Omitted before the first reply.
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

In the **High Precision Time Sync** section of the web portal. Disabled by default.

* **High Precision Sync Enabled:** the measuring task starts only when enabled.
* **NTP Server (local recommended):** Required when enabled. Only **one server** can be configured: every device must follow the same time reference, and a fallback server would be a different one. A shared local network NTP server is strongly recommended, ideally by IP address.

---

## Operation

Each sync sends a 5-packet burst and uses the lowest-RTT sample. A sample is accepted only if
* its RTT is at most 3 ms above the lowest RTT of the last 8 bursts, and
* its offset differs from the previous accepted one by at most `3 ms + 30 ppm × elapsed time`.

Otherwise the previous offset stays in use, even if the server is unreachable for a longer time. A real time jump (e.g. the server time stepped) is accepted after 3 consecutive samples agreeing with each other. Schedule: 10 seconds until 4 accepted syncs and after a rejected sample, 60 seconds afterwards. If the server does not reply, the next try is after 10 seconds, after the 6th consecutive failure every 60 seconds; after 2 consecutive failures the 4 fast syncs start again when the server replies. This assumes a local NTP server; public servers (e.g. `pool.ntp.org`) should not be queried this often.

---

## Web UI Info Page

The **High Precision Time Sync** section on the **Device Information** page only indicates when it is disabled; when enabled it shows the last accepted sync, the countdown to the next sync, the server IP (with the hostname in parentheses if configured by name), and the last `RTT` and offset change (`td`).
