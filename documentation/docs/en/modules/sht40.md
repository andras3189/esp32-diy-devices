# SHT40 Module

The **SHT40** module interfaces with the Sensirion high-precision digital temperature and relative humidity sensor via the I2C bus.

---

## Operating Behavior

* **Measurement Cycle:** The sensor performs automatic background readings every **5 seconds**.
* **Publication Behavior:** Readings are not streamed continuously over MQTT after each sample. Instead, the most recent temperature and humidity values are included in the centralized `<topic>/status` payload during periodic status reports or when queried.

---

## MQTT Interface

### Publications

#### Status Message

* **Topic:** `<topic>/status`
* **JSON Fields:**
  * `sht40.temperature`: Temperature in degrees Celsius (°C).
  * `sht40.humidity`: Relative humidity percentage (%RH).

**Example Payload:**
```json
{
  "sht40": {
    "temperature": 23.62478,
    "humidity": 53.9012
  }
}
```

#### Telemetry Message

* **Topic:** `<topic>/telemetry`
* **JSON Fields:**
  * `sht40_errors`: Count of failed read attempts or I2C bus communication errors.

**Example Payload:**
```json
{
  "sht40_errors": 0
}
```
