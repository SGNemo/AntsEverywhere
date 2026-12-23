# TonLab: Geräusche und Musik

Alles, was im Spiel zu hören ist, entsteht hier. Herkunft und Lizenzen: `Unreal/AntsEverywhere/Rohdaten/Ton/LIZENZEN.md`.

| Datei | Zweck |
|---|---|
| `klaenge.py` | rechnet alle Geräusche (`S_*`) nach `Rohdaten/Ton`, 10 s |
| `musik.py BANK.sf2 ZIEL` | spielt fünf eigene Stücke (Ersatz) nach ZIEL ein, Noten stehen in der Datei; Klangbank und Pakete siehe Kopf |
| `main.cpp` (`tonlab`) | `pruefen` = Prüfungen der Tonregie, `probe > ton.txt` = 70 s Terrarium (Tag, dann Nacht), `probe film` = der Film |
| `mischen.py ton.txt aus.wav` | macht aus der Probe eine Tondatei, `--ohne-musik` nur Geräusche |

    cmake -S Tools/TonLab -B build && cmake --build build -j --target tonlab
    build/tonlab pruefen
    build/tonlab probe > ton.txt && python3 Tools/TonLab/mischen.py ton.txt probe.wav

## So hängt es im Spiel zusammen

- `Private/Ton/Core/TonRegie` (ohne Unreal) entscheidet, was man hört: Zimmer, Wind am Tag, Grillen in warmen Nächten, Eingriffe, Musik.
- Nur, was man auch vor einem echten Terrarium hören würde: Schritte, Graben und fallende Körner hat der Nutzer am 23.12.2026 abgelehnt,
  Wasser vorerst auch (gerechnet klang es wie unter Wasser; falls es wiederkommt, besser echte Aufnahmen mit CC0).
- `UAntSound` (`Public/AntSound.h`) spielt das ab, dazu Eingriffe (`UAntSound::Action`), Knöpfe (`Click`) und Musik.
- Musik: nach Tageszeit und Jahreszeit, zwischen zwei Stücken 70 bis 160 s Stille. Der Hochzeitsflug ist ein schneller Walzer (ein Takt = eine Sekunde),
  auf die Szenen des 66-s-Films gelegt.
- Die sechs Stücke im Spiel stammen vom Nutzer (Google Flow Music). `musik.py` spielt die früheren eigenen Fassungen ein, als Ersatz ohne offene Rechte.
  Fremde Stücke auf -20 LUFS bringen (Film -18), 48 kHz, OGG, Herkunft in `LIZENZEN.md`.
- Import: `Content/Python/ae_ton.py`. Neue oder geänderte Dateien brauchen eine höhere `VERSION` in `ae_aufbau.py`.
- Regler: Einstellungen, Reiter "Ton". Konsole: `ant.ton`, `ant.ton musik 50`, `ant.ton S_Klopfen`.

Neuer Klang: Datei erzeugen, in `TonRegie.h` (Aufzählung) und `TonRegie.cpp` (Name) eintragen, auslösen.
