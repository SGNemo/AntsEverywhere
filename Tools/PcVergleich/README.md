# Vorher/Nachher-Vergleich auf dem PC

Misst zwei **fertig gebaute** Projektordner abwechselnd mit `ant.bench`, macht von beiden dieselben sechs Bilder und schreibt
`bericht.html` (zum Ansehen) und `bericht.md`. Baut nichts, ändert nichts am Projekt außer `Saved/`.

```
"G:\UnrealEngine\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" Tools\PcVergleich\vergleich.py ^
  --alt "E:\...-backup-...\Unreal\AntsEverywhere" --neu "G:\Projekte\AntsEverywhere-Unreal\Unreal\AntsEverywhere" --ziel "G:\Projekte\AntsEverywhere-Unreal\_lokal\Vergleich"
```

- `--probe` prüft nur, ob alles da ist. `--laeufe 1 --mehr ""` ist die kurze Fassung.
- Vor dem Bauen den alten Stand ganz kopieren (mit `Binaries`, `Content`, `Saved`, `DerivedDataCache`), sonst gibt es kein „vorher“.
- Standard: je Stand 3 Läufe mit 2000 Ameisen, dazu je ein Lauf mit 3000 und 4000 (nur neuer Stand). Etwa 35 Minuten.
- „besser“ oder „schlechter“ steht nur da, wenn der Unterschied mindestens 4 % ist und sich die Läufe nicht überlappen.
- Läuft schon ein Unreal, bricht das Skript ab. Es beendet nur Prozesse, die es selbst gestartet hat.
- Nicht laufen lassen, während auf dem PC gespielt wird: Das stört beides.
- `bilder.py` nimmt immer Nest 4242 und feste Kamerapunkte. Die Ameisen stehen trotzdem nie ganz gleich.
- `test_vergleich.py` prüft das Skript ohne Unreal mit einem Ersatz-Editor.
