# SimCore – die Ameisen-Simulation in C++ (ohne Engine)

Hier entsteht der Simulationskern für die Unreal-Version: Boden/Sandphysik, Ameisenverhalten, Laufen, Futter.
Er hängt weder von Unreal noch von Unity ab, wird in der Cloud mit CMake gebaut und im Unreal-Projekt als Modul eingebunden.
Regeln für die Übersetzung und das Prüfen: [PORTING.md](PORTING.md).

## Abnahme (Tests aus dem Studien-Dokument)

`SimCore/build/antsim abnahme [--test graben,ruhe,...] [--quick|--full] [--seed N] [--jobs N] [--set name=wert]... [--out datei.md]`
rechnet die 17 Abnahmetests aus dem Doc-Abschnitt "Abnahme" und gibt eine Tabelle Soll / Ist / Ergebnis aus.
`--list` zeigt Nummern und Kurznamen. "fehlt" = noch nicht messbar (Schalter des Moduls aus, z. B. `foragingOn`,
oder Messung noch nicht gebaut), nie bestanden. Mit `--set yearOn=1` usw. prüft ein Paket sein Modul.
Jeder Versuch läuft als eigener Prozess (parallel). `--quick` kürzt (Graben 12 statt 24 h), `--full` nimmt
zusätzlich 300 Ameisen. Exit 3 = mindestens ein Test nicht bestanden. Neue Messungen: `cli/Abnahme.cpp`
(Liste `Tests()`, Versuche in `Runs()`); Jahrestests lesen die Werte aus `antsim jahr` (cli/year.cpp).
Mehrere Läufe zusammenfassen (je Test wie oft bestanden, Spanne der Werte):
`python3 SimCore/tools/abnahme_sammeln.py --out sammel.md seed1.md seed2.md seed3.md`.

## Körper prüfen (Clipping und Tempo)

`SimCore/build/antsim bodies --minutes 30 --frames 300 [--ants 2000 --set startWorkers=2000] [--old] [--profile]`
rechnet erst die Kolonie vor und zeichnet dann Körper-Frames wie das Spiel (60 Bilder/s). Ausgabe: Anteil der Ameisen,
die in einer anderen Ameise, im Sand/Glas oder in Brut stecken (ab 0,1 mm), und die Rechenzeit je Frame.
`--old` = Vergleich ohne Abstandsfeld und Kapsel-Kollision. Die Kollision stellt man mit `collideIterations`
(0 = aus) und `collideSoft` ein.

## Feste Umgebung prüfen

`SimCore/build/antsim habitat` zeigt die Karte der festen Umgebung (Habitat.h: Zuckerwasser, Eiweiß, Wasser, Blattlauspflanze,
Lampe, feuchte Seite, Abfallecke), den Tagesgang der Temperatur und prüft Läuse, Vorräte und die Eingriffe des Halters.
Alles daran ist fest gesetzt (kein Seed). `--set habitatOn=0` rechnet ohne Umgebung wie früher.
