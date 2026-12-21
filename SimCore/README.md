# SimCore – die Ameisen-Simulation in C++ (ohne Engine)

Hier entsteht der Simulationskern für die Unreal-Version: Boden/Sandphysik, Ameisenverhalten, Laufen, Futter.
Er hängt weder von Unreal noch von Unity ab, wird in der Cloud mit CMake gebaut und im Unreal-Projekt als Modul eingebunden.
Regeln für die Übersetzung und das Prüfen: [PORTING.md](PORTING.md).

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
