# Audio Modul

Az **Audio** modul lehetővé teszi WAV és MP3 hangfájlok és hangfolyamok lejátszását az eszközön (pl. I2S DAC-on vagy erősítőn keresztül).

---

## Főbb Jellemzők

* **Támogatott formátumok:**
  * **WAV (`.wav`):** 8-bit, 16-bit, 24-bit és 32-bit egész (PCM), valamint 32-bit IEEE lebegőpontos (float) WAV fájlok (mono vagy sztereó), szabványos és kiterjesztett fejlécekkel, tetszőleges RIFF metaadat chunkokkal.
  * **MP3 (`.mp3`):** Mono és sztereó MP3 fájlok.
* **10 független lejátszási csatorna (Sink 0–9):**
  * Minden sinkhez egyedi hangerő állítható be (0–100 közötti érték).
  * **Prioritásos megszakítás:** Egy alacsonyabb sorszámú sinken indított lejátszás megszakítja a magasabb sorszámú sinken futó lejátszást (pl. a 0-s sink leállítja az 1-9-es sinkeket).
* **Lejátszási források:**
  * **Flash tároló:** Belső flash memóriából történő lejátszás (a flash mérete korlátozott, tipikusan 8MB; használatához a [File storage modul](file-storage.md) szükséges).
  * **Hálózati URL (HTTP/HTTPS stream):** Lokális vagy távoli HTTP/HTTPS szerverről történő közvetlen letöltés és lejátszás. A HTTPS stream lejátszás közben kb. **35 KB-tal több belső RAM**-ot foglal (kapcsolódáskor további kb. 10–15 KB-ot), ha az MQTT is SSL-t használ, ezen felül. Helyi hálózaton lévő fájlokhoz a sima HTTP ajánlott.
* **Szüneteltetés és folytatás (Pause / Resume):** Az aktív lejátszás szüneteltethető és folytatható a pufferelt adatok elvesztése nélkül (HTTP letöltésnél a modul `Range` kéréssel onnan folytatja a letöltést, ahol a szüneteltetéskor abbamaradt).
* **Pufferelés és előpuffer (Prebuffer):**
  * A lejátszás dedikált puffert használ (általában 4MB PSRAM).
  * A lejátszás csak akkor indul el, ha a puffer elér egy előre meghatározott időtartamnak megfelelő töltöttséget (prebuffer idő ezredmásodpercben). Ez URL és belső fájl esetén külön konfigurálható a beállításokban.
* **Időzített indítás:** Lehetőség van a lejátszást egy adott jövőbeli időpontban kezdeni (`startAt` mező). Ez a pillanatnyi idő és legfeljebb `now + 15 másodperc` közé eshet (epoch millis formátumban).

!!! warning "Fontos figyelmeztetés a hangerő állításáról"
    A sinkek hangerejének túl gyakori állítása és elmentése nem ajánlott a flash memória véges írási ciklusszáma (elhasználódása) miatt!

---

## MQTT Interfész

### Feliratkozások (Parancsok)

!!! info "Egyedi és Közös (Common) Topic Támogatás"
    Az alábbi parancstopicok mind az eszköz egyedi alap topicjára (`<topic>/command/...`), mind a webes beállításokban megadható közös topicra (`<common_topic>/command/...`) feliratkoznak. Ez lehetővé teszi több audio lejátszó egyszerre történő csoportos leállítását, megszólaltatását vagy hangerejének vezérlését.

#### 1. Lejátszás vezérlése (Stop / Pause / Resume)

* **Topic:** `<topic>/command/audio`
* **Üzenet formátum:** egyszerű string:
  * `stop`: Leállítja a lejátszást és törli a szüneteltetett állapotot.
  * `pause`: Szünetelteti az aktív (`RUNNING`) lejátszást a pufferben lévő adatok megtartásával.
  * `resume`: Folytatja a korábban szüneteltetett lejátszást.

---

#### 2. Flash fájl lejátszása

* **Topic:** `<topic>/command/audio/playFile`
* **JSON Mezők:**
  * `path` (string, kötelező): A fájl elérési útvonala a flash tárolón (pl. `"/doorbell.wav"` vagy `"/alarm.mp3"`).
  * `sink` (szám, kötelező): Célsink indexe (`0`–`9`).
  * `startAt` (szám, opcionális): Lejátszás kívánt kezdő időpontja epoch millis formátumban (`now` és `now + 15s` között).

**Példa azonnali indításra:**
```json
{"path": "/doorbell.wav", "sink": 0}
```

**Példa időzített indításra:**
```json
{"path": "/doorbell.wav", "sink": 0, "startAt": 1791922925635}
```

---

#### 3. URL stream lejátszása

* **Topic:** `<topic>/command/audio/playHost`
* **JSON Mezők:**
  * `url` (string, kötelező): A lejátszandó hangfájl (`.wav` vagy `.mp3`) HTTP/HTTPS elérési útvonala a helyi hálózaton vagy interneten.
  * `sink` (szám, kötelező): Célsink indexe (`0`–`9`).
  * `startAt` (szám, opcionális): Lejátszás indításának időpontja epoch millis formátumban (`now` és `now + 15s` között).

**Példa azonnali lejátszásra:**
```json
{"url": "http://192.168.1.100/doorbell.mp3", "sink": 0}
```

**Példa időzített lejátszásra:**
```json
{"url": "http://192.168.1.100/doorbell.mp3", "sink": 0, "startAt": 1791922925635}
```

---

#### 4. Hangerő beállítása

* **Topic:** `<topic>/command/audio/volume/<sink>`
  * `sink`: Célsink indexe (`0`–`9`)
* **Üzenet:** A kívánt hangerő értéke számmal kifejezve `0` és `100` között.

---

### Publikációk

#### Állapotváltozás (Státusz)

* **Topic:** `<topic>/status`

A modul lejátszás közben és állapotváltozásokkor publikálja az aktuális állapotot.

* `audio.volume`: 10 elemű tömb a sinkek aktuális hangerejével (`0`–`100`).
* `audio.playState`: A lejátszó belső állapota:
  * `REQUEST_START`
  * `STARTING`
  * `PREBUFFER`
  * `WAITING`
  * `RUNNING`
  * `REQUEST_STOP`
  * `STOPPING`
  * `STOPPED`
  * `UNKNOWN`
* `audio.downloadState`: Az URL letöltés vagy belső fájl beolvasás állapota:
  * `REQUEST_START`
  * `STARTING`
  * `RUNNING`
  * `REQUEST_STOP`
  * `STOPPING`
  * `STOPPED`
  * `UNKNOWN`
* `audio.bufferUsed`: A puffer aktuális foglaltsága bájtban kifejezve (`0` – `4MB`, eszköztől függően változhat).
* `audio.paused`: Logikai érték (`true` vagy `false`), amely jelzi, hogy a lejátszás jelenleg szüneteltetve van-e.

**Példa üzenet:**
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

#### Telemetria

* **Topic:** `<topic>/telemetry`

* `audio_in_errors`: A letöltési hibák száma (a stream nem nyitható meg, 10 másodpercig nem érkezett adat, hiányzó elérési út).
* `audio_out_errors`: Azon kritikus lejátszási hibák száma (dekódolási hiba, beragadt puffer, puffer kiürülés), amelyek a lejátszás megszakadásához vezettek.

**Példa üzenet:**
```json
{
  "audio_in_errors": 0,
  "audio_out_errors": 0
}
```

---

## Beállítások

Az Audio modul webes felületén konfigurálható indítási előpuffer (prebuffer) idők:

* **Fájl indító puffer (ms):** A lejátszás ennyi ezredmásodpercnyi hanganyag beolvasása és pufferelése után indul el, ha a belső flash memóriából történik a lejátszás (a modul a formátum becsült bájtrátája alapján számolja át bájtokra).
  * *Alapértelmezett érték:* **500 ms** (PSRAM-mal) / **250 ms** (PSRAM nélkül).
* **Hálózati indító puffer (ms):** A lejátszás ennyi ezredmásodpercnyi hanganyag letöltése és pufferelése után indul el, ha HTTP/HTTPS URL-ről történik a lejátszás.
  * *Alapértelmezett érték:* **2000 ms** (PSRAM-mal) / **500 ms** (PSRAM nélkül). Akadozva induló hálózati lejátszás esetén érdemes megemelni ezt az értéket.

