# Tests für schwächere PCs

`stufen_messen.bat` startet das Spiel dreimal und misst jedes Mal alle vier Grafikstufen mit 2000 Ameisen (normal, nah an der Scheibe, Zeitraffer 100×).
Lauf 1 nutzt den ganzen Prozessor, Lauf 2 nur 4 Kerne, Lauf 3 nur 2 Kerne. Ergebnis: drei `bench_*.md` in `Unreal/AntsEverywhere/Saved/AntBench`.

Einzeln: Konsole `ant.bench 2000 stufen`, Stufe von Hand `ant.grafik 0` bis `ant.grafik 3`, passend zum PC `ant.grafik auto`.

## Worauf achten
- Spalte **GPU ms**: Hängt fast nur an der Grafikkarte. Eine Karte mit einem Viertel der Leistung braucht grob viermal so lange.
  Für 30 Bilder pro Sekunde dürfen es höchstens 33 ms sein, für 60 höchstens 16 ms.
- Spalten **Spiel ms** und **Warten ms**: hängen am Prozessor, dafür sind Lauf 2 und 3 da.
- Bringt eine Stufe gegenüber der nächsthöheren kaum etwas, die Werte in `AntUserSettings.cpp` (`GPresets`) anpassen.
- Bild je Stufe ansehen: Bei Niedrig darf die Erde nicht schwarz werden (kein indirektes Licht), Ameisen müssen Schatten haben.

## Grenzen
Die gebremsten Läufe ahmen nur den Prozessor nach. Speicher der Grafikkarte, alte Treiber und Karten ohne Raytracing zeigt nur ein echter zweiter PC.
