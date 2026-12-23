# TonLab: Geräusche und Musik

Alles, was im Spiel zu hören ist, entsteht hier. Herkunft und Lizenzen: `Unreal/AntsEverywhere/Rohdaten/Ton/LIZENZEN.md`.

| Datei | Zweck |
|---|---|
| `klaenge.py` | rechnet alle Geräusche (`S_*`) nach `Rohdaten/Ton`, 10 s |
| `musik.py BANK.sf2` | spielt die fünf Stücke (`M_*`) ein, Noten stehen in der Datei; Klangbank und Pakete siehe Kopf |
| `main.cpp` (`tonlab`) | `pruefen` = Prüfungen der Tonregie, `probe 300 > ton.txt` = 80 s Kamerafahrt an ein echtes Nest |
| `mischen.py ton.txt aus.wav` | macht aus der Probe eine Tondatei, `--ohne-musik` nur Geräusche |

    cmake -S Tools/TonLab -B build && cmake --build build -j --target tonlab
    build/tonlab pruefen
    build/tonlab probe 300 > ton.txt && python3 Tools/TonLab/mischen.py ton.txt probe.wav

## So hängt es im Spiel zusammen

- `Private/Ton/Core/TonRegie` (ohne Unreal) entscheidet, was man hört: Sie liest die Simulation und die Kamera. Weit weg nur das Zimmer, nah am
  Glas Graben, fallende Krümel, Rieseln und Schritte. Jeder Klang gehört zu einem echten Ereignis; höchstens 9 Einzelklänge je Sekunde.
- `UAntSound` (`Public/AntSound.h`) spielt das ab, dazu Eingriffe (`UAntSound::Action`), Knöpfe (`Click`) und Musik.
- Musik: nach Tageszeit und Jahreszeit, zwischen zwei Stücken 70 bis 160 s Stille. Das Stück zum Hochzeitsflug ist auf den 66-s-Film geschnitten.
- Import: `Content/Python/ae_ton.py`. Neue oder geänderte Dateien brauchen eine höhere `VERSION` in `ae_aufbau.py`.
- Regler: Einstellungen, Reiter "Ton". Konsole: `ant.ton`, `ant.ton musik 50`, `ant.ton S_Graben_1`.

Neuer Klang: Datei erzeugen, in `TonRegie.h` (Aufzählung) und `TonRegie.cpp` (Name, Anzahl Fassungen) eintragen, auslösen.
