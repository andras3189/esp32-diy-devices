# WiFi Modul

A **WiFi** modul felelős az ESP32 vezeték nélküli hálózati kommunikációjáért, a beállítási hozzáférési pont (AP) üzemeltetéséért, valamint a helyi Wi-Fi infrastruktúrához (STA mód) való csatlakozásért.

---

## Működés

* **Üzemmódok:**
  * **AP (Access Point) mód:** Saját Wi-Fi hozzáférési pontot hoz létre a kezdeti beállítások és hálózati konfiguráció elvégzéséhez.
  * **STA (Station) mód:** Kliensként kapcsolódik a megadott helyi Wi-Fi hálózathoz.
  * *Fontos:* Az AP és STA mód **egyszerre nem futhat**.
* **AP mód aktiválása:** Az eszköz indulásakor a hardver gomb használatával kényszeríthető az AP mód indítása, amennyiben a csatlakozás sikertelen vagy a beállítások módosítása szükséges. Lásd a részletes leírást a [Quick start 3. pontjában](../how-to/quick-start.md#3-sikertelen-csatlakozas-ap-mod-kenyszeritese).
* **Mesh és jelerősítő (Extender) kezelés:**  
  Több hozzáférési pontból álló mesh vagy jeltoldó hálózat esetén az eszköz az indulásakor észlelhető **legerősebb jelet sugárzó AP-hoz kapcsolódik, és annál marad a következő újraindulásig**.

---

## Beállítások

A WiFi modul konfigurációja a webes felületen vagy az induló AP portálon keresztül állítható be:

* **SSID:** A helyi vezeték nélküli hálózat neve.
* **Jelszó:** A csatlakozáshoz szükséges WPA2/WPA3 hálózati jelszó.
* **Wi-Fi Energiatakarékosság (Modem Sleep):** A Wi-Fi modem energiatakarékos módjának ki-/bekapcsolása (alapértelmezett: bekapcsolva). Kikapcsolása alacsonyabb hálózati késleltetést eredményezhet magasabb fogyasztás mellett.
