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
Die Jahrestests 8 bis 14 messen zweimal: in der Bilanz (`antsim jahr`) und im laufenden Spiel (Versuche `lebend` und `jahr8` … `jahr14`, meist Z = 1000;
12 Lebensdauer, 2. Winter und durchlebter Winter mit Dursttoten nur mit `--full`). Die Tabelle zeigt beide Werte; bestanden nur, wenn beide bestehen.
Tests mit kleinen Zahlen rechnen live mehrere Unterseeds (Seed × 100 + k, Helfer `Repeat`, parallel als Prozesse):
4 Schalenwahl 4 Paare (`--quick` 2, `--full` 8), 6 Rekrutierung 3 (2, 6), 9 Wachstum 4 (`--full` 6, Mittelwert gegen das Fenster, ± zeigt die Streuung), 10 Hunger 4 (6) zusammengezählt, 13 Hitze 5 + 3 (5).
Test 15 bewertet reine Gruppen (nur Innendienst, nur Sammlerinnen, je 40, ohne Brut und Königin, wie Depickère 2004), das gemischte Nest steht zur Info dabei.
Zusatz 18 `larvenfutter` steht nicht im Doc und läuft nur mit `--full`: 3 Nester über 100 Kolonietage (Z = 100), Futterstand der Larven von Tag 60 bis 100 im Mittel mindestens 0,75 (Annahme; Larvenhunger vor PR 320: rund 0,5, danach rund 0,95).
Mehrere Läufe zusammenfassen (je Test wie oft bestanden, Spanne der Werte):
`python3 SimCore/tools/abnahme_sammeln.py --out sammel.md seed1.md seed2.md seed3.md`.

## Körper prüfen (Clipping und Tempo)

`SimCore/build/antsim bodies --minutes 30 --frames 300 [--ants 2000 --set startWorkers=2000] [--old] [--profile]`
rechnet erst die Kolonie vor und zeichnet dann Körper-Frames wie das Spiel (60 Bilder/s). Ausgabe: Anteil der Ameisen,
die in einer anderen Ameise, im Sand/Glas oder in Brut stecken (ab 0,1 mm), und die Rechenzeit je Frame.
`--old` = Vergleich ohne Abstandsfeld und Kapsel-Kollision. Die Kollision stellt man mit `collideIterations`
(0 = aus) und `collideSoft` ein.

## Spielstart im Reagenzglas prüfen

`SimCore/build/antsim start [--seed N]` lässt eine Königin im Reagenzglas gründen (`FoundingTube`), setzt die Kolonie mit
`year.startStage = 1` und `year.tubeDays` ins Terrarium und prüft, dass dort genau dieselben Tiere ankommen (~5 s).

## Spielstand (speichern und laden)

`SaveGame.h` speichert die ganze Welt. Es gibt keine Liste zum Pflegen: `tools/gen_save.py` liest die Header und nimmt jedes
Feld, das von `SimWorld` aus erreichbar ist (läuft beim Bauen von selbst, `src/SaveFields.inl` mit einchecken).

- Neues Feld: nichts zu tun. In älteren Spielständen fehlt es und behält den Wert aus `Init`.
- Reiner Zwischenwert (wird jeden Tick neu gerechnet, nur Bild, zeigt auf fremden Speicher): `// [nicht speichern]` an das Feld.
- Feld umbenennen heißt: alte Spielstände verlieren den Wert. Neue Zähler (`AntStat` usw.) und Arten nur hinten anhängen,
  alte Nummern nie neu vergeben, denn im Spielstand stehen die Zahlen.
- Zustand gehört in ein Feld, nicht in eine `static`-Variable einer .cpp, sonst fehlt er nach dem Laden.
- Einstellungen: gespeichert werden nur Abweichungen vom Standard und die Maße des Terrariums. Neue Standardwerte gelten so auch
  für alte Kolonien.

`SimCore/build/antsim spielstand [--small] [--seed N] [--hours H] [--set ...]` speichert nach H Stunden, lädt in eine frische Welt
und vergleicht beide 10 Minuten lang Feld für Feld. Meldet es einen Unterschied, fehlt genau dieses Feld (falsch als
`[nicht speichern]` markiert) oder es hängt an etwas, das erst im Lauf angelegt wird.
`--datei X.antsave` lädt einen älteren Stand. `spielstaende/` enthält je Dateiformat einen, die Prüfung lädt sie bei jedem PR.

`SimCore/build/antsim belastung [--runden N] [--seed N]` spielt wie ein ungeduldiger Halter (gießen, Eingriffe, Winter, anstecken,
speichern, laden, vorspulen) und prüft danach, ob die Welt noch stimmt. Falsche Speicherzugriffe findet er nur in einem eigenen Bau mit
`-DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1 -g1" -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF`
`-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"` (mit -O2 braucht eine Datei viele Minuten).

`SimCore/build/antsim dauerlauf [--small] [--seed N] [--tage 365] [--speichern 5] [--anstecken TAG] [--out X.antsave]` rechnet eine
Kolonie ein ganzes Jahr, doppelt: einmal am Stück, einmal alle paar Tage gespeichert und neu geladen. Beide müssen bitgleich bleiben.
Prüft dazu jeden Kolonietag Zustand, Sandbilanz und ungültige Zahlen. Dauert Stunden, je Kern ein Lauf (`taskset -c N`).

Im Spiel: `Private/AntSave` (Dateien, eine je Kolonie mit Sicherung, in `%LOCALAPPDATA%/AntsEverywhere/Kolonien`) und
`AAntTerrarium::SaveColony`/`LoadColony` (alle 5 Minuten, vor Neustart, beim Beenden). Konsole: `ant.speichern`, `ant.laden`.
Eigene Angaben des Spiels (Kamera, Schalter) gehören in `SaveInfo::extra`, nie fertige Texte (Sprache kann wechseln).

## Feste Umgebung prüfen

`SimCore/build/antsim habitat` zeigt die Karte der festen Umgebung (Habitat.h: Zuckerwasser, Eiweiß, Wasser, Blattlauspflanze,
Lampe, feuchte Seite, Abfallecke), den Tagesgang der Temperatur und prüft Läuse, Vorräte und die Eingriffe des Halters.
Alles daran ist fest gesetzt (kein Seed). `--set habitatOn=0` rechnet ohne Umgebung wie früher.

## Marienkäfer prüfen

`SimCore/build/antsim kaefer --hours 1 --seed 1` lässt 25 Marienkäfer nacheinander an der Läusepflanze landen (HabitatBeetle.cpp):
Wie viele werden angegriffen (Studie 25 von 25), wie lange (47 ± 30 s), was fressen sie mit und ohne Ameisen, bleibt bei
endlosen Vorräten die Untergrenze `aphidMin`? `--set beetleOn=0` schaltet Besuche aus, `beetlePerDay` ist die Häufigkeit.

## Rundes Glas prüfen

`--set roundGlass=1` (bei jedem Befehl) nimmt einen Glaszylinder mit gleicher Grundfläche und Höhe statt des Kastens
(`GridInfo::CreateRound`; Spalten außerhalb gelten als Glas, wie die Lücke beim Anstecken).
`SimCore/build/antsim aufgaben [--seed N] [--hours H]` misst die Aufgabenwahl: Zeitanteil je Aufgabe und Rolle, Hunger der
Larven, Verhalten bei Kälte (Kälteprobe: `--set startWorkers=80 --set roomTemp=6 --set heatTemp=6 --set skipWinter=0`).

`SimCore/build/antsim aktiv [--seed N] [--hours H]` misst, wer wann wie aktiv ist: Verlauf nach dem Einsetzen, Tag gegen Nacht,
Fleiß je Tier (Rangkorrelation erste gegen zweite Hälfte). `aktiv-weg` entfernt nach der halben Zeit die aktivsten 10 %,
`aktiv-futter` misst 90 min nach einer Hungerzeit, wer wie viel Futter weitergibt. Fleiß braucht mindestens 14 Kolonietage (3,4 h),
der Tagesgang einen langsamen Zeitraffer (`--set timeLapse=10 --set unrestDays=0 --hours 7.2`), sonst überwiegt der Zufall.

`SimCore/build/antsim rund [--seed N] [--hours H]` prüft: nichts geht durch die Wölbung, Sandbilanz, Mesh liegt glatt am
Glas. Dazu ein Bild `rund_seedN.ppm`: abgerollte Glaswand (Mitte = vorne) und Blick von oben.
Lagen als Anteil 0..1 rechnet `GridInfo::PlaceXZ` in Spalten um, `WallDist` gibt den Abstand zum Glas (rund und eckig).
