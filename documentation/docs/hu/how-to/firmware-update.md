# Firmware Update (Frissítés)

Az eszköz firmware-je a beépített webszerveren keresztül egyszerűen frissíthető az új bináris (`.bin`) fájl feltöltésével.

A hivatalos firmware binárisok és a változásnapló (changelog) az összes hardvermodellhez elérhető a [**Firmware Releases GitHub repositoryban**](https://github.com/andras3189/firmware-releases).

---

## Frissítés menete

1. Töltsd le a hardvermodellednek megfelelő firmware fájlt (`.bin`) a [Firmware Releases repositoryból](https://github.com/andras3189/firmware-releases) (a pontos modellt az eszköz webes felületén az **Eszköz információk** menüpontban ellenőrizheted).
2. Nyisd meg az eszköz webes felületét a böngésződben:  
   `http://<ESZKÖZ_IP>`
3. Válaszd a menüben a **Firmware update** menüpontot.
4. Válaszd ki és töltsd fel a letöltött firmware fájlt (`.bin` formátum).
5. Várd meg, amíg a feltöltés és a frissítés befejeződik.
6. A folyamat végén az eszköz automatikusan újraindul az új firmware-rel.

---

## Automatikus visszaállás

Az új firmware csak akkor válik véglegessé, ha **60 másodpercig** fut, és közben működik a webes felület. Ha az eszköz ezalatt újraindul (hiba, lefagyás, áramszünet), a **korábbi firmware-rel** indul el újra.

* A frissítés utáni első percben ne áramtalanítsd az eszközt.
* Ha frissítés után a korábbi verzió fut (a verziót az **Eszköz információk** menüpontban ellenőrizheted), az új firmware nem indult el rendesen: próbáld újra a frissítést, és ha ismét előfordul, jelezd az eszköz modelljével és a firmware verziójával.
* A webes felületről indított újraindítások (beállítások mentése, **Eszköz Újraindítása**, **Gyári Visszaállítás**, újabb firmware frissítés) és az MQTT `restart` parancs megtartják a futó firmware-t. Az első percben más módon indított újraindítás (pl. a Button box [újraindító gombja](../modules/gomb-matrix.md)) a korábbi firmware-t indítja el.
