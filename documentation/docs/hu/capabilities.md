# Képességek és korlátok

Ez az oldal összefoglalja a webes beállítófelületen megadható paraméterek, valamint az egyes modulok által fogadott és küldött MQTT üzenetek karakterhossz-korlátait, megengedett értéktartományait és alapértelmezett értékeit.

---

## 1. Webes beállítások (UI) korlátai

| Modul | Beállítás | Típus | Korlát / Megengedett értékek | Alapértelmezett |
| :--- | :--- | :--- | :--- | :--- |
| **General** | Eszköz neve | Szöveg | Max 64 karakter | Eszköz hosztneve |
| **General** | Nyelv | Választó | `English`, `Magyar` | `English` |
| **Web Admin** | Hitelesítés bekapcsolva | Jelölőnégyzet | Bekapcsolva / Kikapcsolva | Kikapcsolva |
| **Web Admin** | Adminisztrátor név | Szöveg | Max 64 karakter | Üres |
| **Web Admin** | Adminisztrátor jelszó | Jelszó | Max 64 karakter | Üres |
| **WiFi** | WiFi SSID | Szöveg | 1 – 32 karakter (kötelező) | Üres |
| **WiFi** | WiFi jelszó | Jelszó | Max 64 karakter | Üres |
| **WiFi** | Wi-Fi alvó mód | Jelölőnégyzet | Bekapcsolva / Kikapcsolva | Bekapcsolva |
| **MQTT** | Aktív | Jelölőnégyzet | Bekapcsolva / Kikapcsolva | Kikapcsolva |
| **MQTT** | Broker | Szöveg | Max 64 karakter | Üres |
| **MQTT** | Port | Szám | `1` – `65535` | `1883` |
| **MQTT** | SSL engedélyezése | Jelölőnégyzet | Bekapcsolva / Kikapcsolva | Kikapcsolva |
| **MQTT** | Insecure SSL | Jelölőnégyzet | Bekapcsolva / Kikapcsolva | Kikapcsolva |
| **MQTT** | Alap topic (Base topic) | Szöveg | Max 64 karakter (ajánlott: max 25) | Üres |
| **MQTT** | Közös alap topic (Common base topic) | Szöveg | Max 64 karakter (ajánlott: max 25) | Üres |
| **MQTT** | Kliens ID (Client ID) | Szöveg | Max 64 karakter | Üres |
| **MQTT** | Felhasználó (Username) | Szöveg | Max 64 karakter | Üres |
| **MQTT** | Jelszó (Password) | Jelszó | Max 64 karakter | Üres |
| **MQTT** | Életben tartás (Keep Alive, mp) | Szám | `1` – `65535` | `30` |
| **MQTT** | Puffer méret (Buffer size, bájt) | Szám | `1` – `65535` (ajánlott: `512` – `1024`) | `512` |
| **MQTT** | CA Tanúsítvány (CA Certificate) | Szöveg (PEM) | Max 4095 karakter | Üres |
| **Time (NTP)** | NTP szerver 1 | Szöveg | 1 – 64 karakter (kötelező) | `pool.ntp.org` |
| **Time (NTP)** | NTP szerver 2 | Szöveg | Max 64 karakter (opcionális) | Üres |
| **Time (NTP)** | NTP szerver 3 | Szöveg | Max 64 karakter (opcionális) | Üres |
| **Time (NTP)** | Időzóna (POSIX TZ) | Szöveg | 1 – 64 karakter (kötelező) | `CET-1CEST,M3.5.0/2,M10.5.0/3` |
| **Time (NTP)** | Szinkronizálási időköz (perc) | Szám | Min `1` | `15` |
| **High Precision Time** | Nagy pontosságú szinkron bekapcsolva | Jelölőnégyzet | Bekapcsolva / Kikapcsolva (csak Audio player) | Kikapcsolva |
| **High Precision Time** | NTP szerver | Szöveg | Max 64 karakter (bekapcsolt állapotban kötelező) | Üres |
| **Audio** | Fájl indító puffer (ms) | Szám | Min `0` | `500` (PSRAM-mal) / `250` (PSRAM nélkül) |
| **Audio** | Hálózati indító puffer (ms) | Szám | Min `0` | `2000` (PSRAM-mal) / `500` (PSRAM nélkül) |
| **Napló** | Naplózási szint | Választó | `Hiba`, `Figyelmeztetés`, `Információ`, `Debug` | `Információ` |

---

## 2. MQTT Feliratkozások (Parancsok) korlátai

!!! info "MQTT csomagpuffer korlát"
    Minden bejövő MQTT üzenetnek (a teljes topic hossza és az üzenet hossza együttvéve) bele kell férnie a beállított **MQTT Puffer méretbe** is (alapértelmezetten: **512 bájt**).

| Modul | Topic | Max topic hossz | Max üzenet hossz | Üzenet formátum és mezőkorlátok |
| :--- | :--- | :--- | :--- | :--- |
| **General** | `<topic>/command` | Max 99 karakter | Max 31 karakter | Szöveg: `status_update`, `telemetry_update` vagy `restart` |
| **Audio** | `<topic>/command/audio`<br>`<common_topic>/command/audio` | Max 49 karakter | Max 31 karakter | Szöveg: `stop`, `pause` vagy `resume` |
| **Audio** | `<topic>/command/audio/playFile`<br>`<common_topic>/command/audio/playFile` | Max 49 karakter | Max 511 karakter | JSON:<br>• `path`: max 255 karakter (`.wav` vagy `.mp3`)<br>• `sink`: `0` – `9`<br>• `startAt` *(opcionális)*: epoch ms (`now` és `now + 15000` ms között) |
| **Audio** | `<topic>/command/audio/playHost`<br>`<common_topic>/command/audio/playHost` | Max 49 karakter | Max 511 karakter | JSON:<br>• `url`: max 255 karakter (`.wav` vagy `.mp3`)<br>• `sink`: `0` – `9`<br>• `startAt` *(opcionális)*: epoch ms (`now` és `now + 15000` ms között) |
| **Audio** | `<topic>/command/audio/volume/<sink>`<br>`<common_topic>/command/audio/volume/<sink>` | Max 49 karakter | Max 4 karakter | `<sink>`: `0` – `9`<br>Üzenet: egész szám `0` – `100` között |
| **File storage** | `<topic>/command/fs`<br>`<common_topic>/command/fs` | Max 63 karakter | Max 511 karakter | JSON:<br>• `action`: `upload`, `delete` vagy `list`<br>• `url`: max 255 karakter (fájlméret ≤ szabad flash tárhely)<br>• `target`: max 62 karakter (vagy 63 karakter kezdő `/`-rel) |
| **RGB LED** | `<topic>/command/rgb/rgbLed/o_br` | Max 49 karakter | Max 7 karakter | Egész szám: `0` – `255` |
| **RGB LED** | `<topic>/command/rgb/rgbLed/color/<index>` | Max 49 karakter | Max 31 karakter | `<index>`: `0`+<br>Üzenet: `r,g,b`, ahol mindegyik érték `0` – `255` |

---

## 3. MQTT Publikációk (Állapotok és Telemetria) korlátai

!!! info "MQTT csomagpuffer korlát"
    Minden kimenő MQTT üzenetnek (a teljes topic hossza és az üzenet hossza együttvéve) bele kell férnie a beállított **MQTT Puffer méretbe** (alapértelmezetten: **512 bájt**). Ha egy üzenet ennél hosszabb (például sok fájl listázásakor a File storage modulban), növelje meg a **Puffer méret** értékét az MQTT beállításokban (pl. `1024` bájtra).

| Modul | Topic | Max topic hossz | Max üzenet hossz | Üzenet formátum és értéktartományok |
| :--- | :--- | :--- | :--- | :--- |
| **MQTT** | `<topic>/online` | Max 49 karakter | Max 5 karakter | Szöveg (retained): `true` vagy `false` |
| **General** | `<topic>/status` | Max 99 karakter | Max 511 karakter | Az összes aktív modul egyesített állapot JSON üzenete (`esp.lastResetReason` stb.) |
| **General / Összes** | `<topic>/telemetry` | Max 99 karakter | Max 511 karakter | Egyesített telemetria JSON (120 mp-enként):<br>• `uptime` (ms), `freeheap_percent` (`0`–`100`), `temp_internal` (°C)<br>• `name` (max 64 karakter), `mqtt_errors` (`0`+)<br>• `wifi_errors` (`0`+), `rssi` (dBm)<br>• `rtt` (ms, High Precision NTP), `td` (ms, High Precision NTP)<br>• `audio_in_errors` (`0`+), `audio_out_errors` (`0`+)<br>• `sht40_errors` (`0`+) |
| **Audio** | `<topic>/status` | Max 99 karakter | Max 255 karakter (önálló)<br>Max 511 karakter (teljes státusz) | JSON (`audio`):<br>• `volume`: 10 elemű egész tömb (`0` – `100`)<br>• `playState`, `downloadState`: állapot string<br>• `bufferUsed`: `0` – `4194304` B (PSRAM-mal) / `0` – `16384` B (PSRAM nélkül)<br>• `paused`: `true` / `false` |
| **File storage** | `<topic>/status/fs` | Max 99 karakter | Max 1023 karakter | JSON: `state` (`IDLE`/`RUNNING`), `lastAction`, `lastResult` (`SUCCESS`/`ERROR`/`""`), `remaining` (bájt), `files` (`name` és `size` párok listája) |
| **RGB LED** | `<topic>/status` | Max 99 karakter | Max 255 karakter (önálló)<br>Max 511 karakter (teljes státusz) | JSON (`rgbLed`):<br>• `o_br`: `0` – `255`<br>• `color`: `"r,g,b"` (egyenként `0` – `255`) |
| **SHT40** | `<topic>/status` | Max 99 karakter | Max 511 karakter | JSON (`sht40`): `temperature` (°C), `humidity` (%RH) |
| **Time** | `<topic>/status` | Max 99 karakter | Max 511 karakter | JSON (`system`): `unixTimestamp` (epoch ms), `timeZoneOffset` (`3600` vagy `7200` mp) |
| **Gomb** | `<topic>/status/button_<index>` | Max 99 karakter | Max 14 karakter | `<index>`: `0` – `4`<br>Szöveg: `click`, `doubleClick` vagy `longPressStart` |
| **Gomb mátrix** | `<topic>/button_<row>_<column>` | Max 99 karakter | Max 2 karakter | `<row>`, `<column>`: `0` – `3` (kivéve `3_3`, amely újraindítja az eszközt)<br>Szöveg: `ON` |
| **Rotary encoder** | `<topic>/rotaryencoder_<index>` | Max 99 karakter | Max 9 karakter | `<index>`: `0` – `3`<br>Szöveg: előjeles egész lépésszám (pl. `-3`, `5`) |
