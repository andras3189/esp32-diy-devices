# Audio Module

The **Audio** module provides playback capabilities for WAV and MP3 audio files and streams on the device (via I2S DAC / amplifier).

---

## Key Features

* **Supported Audio Formats:**
  * **WAV (`.wav`):** 8-bit, 16-bit, 24-bit, and 32-bit integer PCM, as well as 32-bit IEEE float WAV files (mono or stereo), supporting standard and extended headers with arbitrary RIFF metadata chunks.
  * **MP3 (`.mp3`):** Mono and stereo MP3 files.
* **10 Independent Audio Sinks (0–9):**
  * Each sink has an independently configurable volume (`0`–`100`).
  * **Priority Interruption:** Playback on a lower-indexed sink interrupts any active playback on higher-indexed sinks (e.g., sink 0 preempts sinks 1–9).
* **Playback Sources:**
  * **Flash Storage:** Playback from internal flash storage (typical capacity is 8MB; requires the [File storage module](file-storage.md)).
  * **Network URL (HTTP/HTTPS Stream):** Direct downloading and playback from a local or remote HTTP/HTTPS URL. An HTTPS stream uses about **35 KB more internal RAM** while it plays (about 10–15 KB more while connecting), on top of the MQTT connection if that uses SSL too. Prefer plain HTTP for files on the local network.
* **Pause & Resume:** Active playback can be paused and resumed without losing buffered data (for HTTP streams, downloading resumes from the last byte offset using HTTP `Range` requests).
* **Buffering & Prebuffer:**
  * Playback utilizes dedicated memory buffering (typically 4MB PSRAM).
  * Audio output only begins once the buffer fills to a pre-configured threshold duration (prebuffer time in milliseconds). This threshold can be configured separately in settings for network streams and local files.
* **Scheduled Playback:** Playback can be scheduled to begin at a specific future timestamp using the `startAt` parameter. This must fall between current device time and `now + 15 seconds` (in epoch milliseconds).

!!! warning "Volume Adjustment Notice"
    Frequent adjustments and writes to sink volume levels are not recommended due to limited flash write cycles (premature flash memory wear).

---

## MQTT Interface

### Subscriptions (Commands)

!!! info "Unique and Common Topic Support"
    All command topics listed below subscribe to both the device-specific base topic (`<topic>/command/...`) and the configurable shared common topic (`<common_topic>/command/...`). This allows simultaneous playback, group stopping, or mass volume changes across multiple audio player nodes at once.

#### 1. Playback Control (Stop / Pause / Resume)

* **Topic:** `<topic>/command/audio`
* **Payload:** raw string:
  * `stop`: Stops playback and clears the pause state.
  * `pause`: Pauses active (`RUNNING`) playback while keeping buffered audio data.
  * `resume`: Resumes previously paused playback.

---

#### 2. Play Local File

* **Topic:** `<topic>/command/audio/playFile`
* **JSON Fields:**
  * `path` (string, required): File path in flash storage (e.g. `"/doorbell.wav"` or `"/alarm.mp3"`).
  * `sink` (number, required): Target sink index (`0`–`9`).
  * `startAt` (number, optional): Playback start timestamp in epoch millis (`now` to `now + 15s`).

**Example immediate playback:**
```json
{"path": "/doorbell.wav", "sink": 0}
```

**Example scheduled playback:**
```json
{"path": "/doorbell.wav", "sink": 0, "startAt": 1791922925635}
```

---

#### 3. Play Remote URL Stream

* **Topic:** `<topic>/command/audio/playHost`
* **JSON Fields:**
  * `url` (string, required): HTTP/HTTPS URL of the audio file (`.wav` or `.mp3`) on LAN or internet.
  * `sink` (number, required): Target sink index (`0`–`9`).
  * `startAt` (number, optional): Playback start timestamp in epoch millis (`now` to `now + 15s`).

**Example immediate stream:**
```json
{"url": "http://192.168.1.100/doorbell.mp3", "sink": 0}
```

**Example scheduled stream:**
```json
{"url": "http://192.168.1.100/doorbell.mp3", "sink": 0, "startAt": 1791922925635}
```

---

#### 4. Set Volume

* **Topic:** `<topic>/command/audio/volume/<sink>`
  * `sink`: Target sink index (`0`–`9`)
* **Payload:** Volume integer between `0` and `100`.

---

### Publications

#### State Changes (Status)

* **Topic:** `<topic>/status`

Published on playback state transitions:

* `audio.volume`: Array of 10 integers representing volumes of sinks 0–9 (`0`–`100`).
* `audio.playState`: Player engine state
  * `REQUEST_START`
  * `STARTING`
  * `PREBUFFER`
  * `WAITING`
  * `RUNNING`
  * `REQUEST_STOP`
  * `STOPPING`
  * `STOPPED`
  * `UNKNOWN`
* `audio.downloadState`: Stream downloader / file reader state:
  * `REQUEST_START`
  * `STARTING`
  * `RUNNING`
  * `REQUEST_STOP`
  * `STOPPING`
  * `STOPPED`
  * `UNKNOWN`
* `audio.bufferUsed`: Current buffer memory utilization in bytes (`0` to `4MB`, depends on hardware).
* `audio.paused`: Boolean flag indicating whether playback is currently paused (`true` or `false`).

**Example Payload:**
```json
{
  "audio": {
    "volume": [5, 5, 18, 5, 5, 3, 5, 5, 5, 1],
    "playState": "RUNNING",
    "downloadState": "STOPPED",
    "bufferUsed": 2715820,
    "paused": false
  }
}
```

---

#### Telemetry

* **Topic:** `<topic>/telemetry`

* `audio_in_errors`: Number of download errors (stream could not be opened, no data received for 10 seconds, missing path).
* `audio_out_errors`: Number of critical playback errors (decoding error, stuck buffer, buffer underrun) that caused playback to abort.

**Example Payload:**
```json
{
  "audio_in_errors": 0,
  "audio_out_errors": 0
}
```

---

## Settings

Configurable buffering parameters in the web portal:

* **File prebuffer (ms):** Playback begins after buffering this duration of audio when playing local files from flash storage (converted to bytes internally based on the format's estimated byte rate).
  * *Default value:* **500 ms** (with PSRAM) / **250 ms** (without PSRAM).
* **URL stream prebuffer (ms):** Playback begins after downloading and buffering this duration of audio when streaming from a remote HTTP/HTTPS URL.
  * *Default value:* **2000 ms** (with PSRAM) / **500 ms** (without PSRAM). Increase this value if network playback starts with stuttering or dropouts.

