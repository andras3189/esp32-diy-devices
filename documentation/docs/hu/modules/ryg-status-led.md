# RYG Status LED Modul

A **RYG status LED** modul egy három különálló (Piros, Sárga, Zöld) LED-ből álló visszajelző csoportot vezérel az eszköz hardveres állapotának és kommunikációjának azonnali vizuális megjelenítésére (például a Button Box előlapján).

---

## Állapotjelzések és Színkódok

A LED-ek működése az alábbi hálózati és rendszerműveleteket tükrözi:

| LED Színe | Jelentés / Esemény | Leírás |
| :--- | :--- | :--- |
| **Piros (Red)** | Wi-Fi kapcsolati hiba | Világít, ha az eszköz nem tud kapcsolódni a konfigurált Wi-Fi hálózathoz. |
| **Sárga (Yellow)** | MQTT kapcsolati hiba | Világít, ha a Wi-Fi kapcsolat él, de az MQTT brokerhez való csatlakozás sikertelen vagy megszakadt. |
| **Zöld (Green)** | MQTT üzenet elküldve | Rövid felvillanással jelzi az MQTT üzenetek sikeres elküldését (pl. gombnyomás vagy enkóder elforgatás esetén). |
