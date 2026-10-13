# Quick Start (Gyors beüzemelés)

A legfontosabb lépések az eszköz első beüzemeléséhez és a helyi Wi-Fi hálózatra való felkapcsolásához.

---

## 1. Csatlakozás a beállítási Wi-Fi-hez

1. Kapcsold be az eszközt.
2. Keress a telefonoddal vagy számítógépeddel Wi-Fi hálózatokat, és csatlakozz az `ESP32_AP_...` kezdetű hozzáférési ponthoz (AP).
3. A böngészőben nyisd meg az eszköz konfigurációs felületét (általában automatikusan felugrik a captive portal, vagy nyisd meg a böngészőben a megadott címet).

---

## 2. Wi-Fi konfiguráció

1. Add meg az otthoni Wi-Fi hálózatod **SSID**-jét és **jelszavát**.
2. Kattints a **Save** gombra.
3. Mentés után az eszköz automatikusan újraindul, és megpróbál felcsatlakozni a megadott Wi-Fi hálózatra.

!!! tip "Statikus IP javaslat"
    A routeredben érdemes **statikus IP-címet (DHCP reservation)** rendelni az eszköz MAC címéhez a stabil elérhetőség és integráció érdekében.

---

## 3. Sikertelen csatlakozás: AP mód kényszerítése

Amennyiben az eszköz nem tud csatlakozni a Wi-Fi hálózathoz, az alábbi lépésekkel újra konfigurációs (AP) módba állítható:

1. Húzd ki az áramellátást.
2. Nyomd le és tartsd lenyomva a beállító gombot (Button box esetén: 1. sor 1. oszlop gombja).
3. Dugd vissza az áramellátást (a gombot továbbra is nyomva tartva).
4. Várj **2 másodpercet**, majd engedd el a gombot.
5. Az eszköz újra AP módban fog futni (`ESP32_AP_...`).
