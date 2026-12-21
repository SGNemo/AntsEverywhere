# ColonyLab – Kolonie ohne Unity simulieren und anschauen

ColonyLab lässt die Simulation **ohne Spiel-Engine** laufen (normales .NET 8, Linux/Windows/macOS),
über simulierte Stunden oder Tage, mit **festem Seed** (gleicher Aufruf = bit-genau gleiches Nest, per Prüfsumme belegt).
Es schreibt Bilder, Kennzahlen und automatische Befunde, damit man Änderungen an Grab-Regeln oder Sandphysik
bewerten kann, ohne jedes Mal den Unity-Editor zu öffnen. Gedacht für Claude-Threads in der Cloud, funktioniert aber
auch lokal.

> **Seit 21.12.2026 rechnet `run` standardmäßig mit dem C++-Kern `SimCore/`** (Quelle der Simulation, siehe
> `SimCore/PORTING.md`). Der C#-Kern unter `Tools/ColonyLab/CsCore` (früher im Unity-Projekt, das gelöscht ist) ist eingefroren; `--engine cs` nutzt ihn noch zum
> Vergleich. `SimCore/compare.sh` vergleicht beide Tick für Tick.

## Schnellstart

```bash
Tools/ColonyLab/colonylab.sh run --hours 2 --seed 1 --name mein_test
```

Beim ersten Aufruf installiert `setup.sh` bei Bedarf das .NET-8-SDK (apt) und lädt die Unity.Mathematics-Quellen
nach `Tools/ColonyLab/.deps/`. Danach baut `colonylab.sh` bei jedem Aufruf inkrementell (1–3 s) – Änderungen am
Simulationscode sind also sofort drin.

Dauer (4 Kerne, Stand 21.12.): Standard-Terrarium (200×180×120 mm, bis 400 Ameisen) ≈ **1 simulierte Stunde in 50 s**.
`--quick` (kleines Terrarium 100×120×60 mm, Bilder nur am Ende) ≈ **1 Stunde in 15 s** – für schnelle Versuche.
Mehrere Seeds laufen gleichzeitig (`--jobs`, Standard = Kernzahl), 4 Seeds kosten so etwa so viel wie 2 nacheinander.
Gebaut wird nur, wenn sich Quellen geändert haben. `--profile` zeigt, welcher Job wie viel Zeit kostet.

## Export als 3D-Modell

```bash
Tools/ColonyLab/colonylab.sh export --hours 4 --seed 1          # schreibt nach Tools/ColonyLab/out/export/
```

Simuliert wie `run` und schreibt dann `sand.glb` (Surface-Nets-Oberfläche wie im Spiel, UV 0 = Feuchte und lose
Krümel), `ameisen.glb` (Ameisen in ihrer Pose mit Beinen/Fühlern, Jungtiere, Königin, Brut, getragene Körner),
vier `marker_*.glb` und `szene.json` (Kastenmaße, Lampe, 4 Kameras). Optionen: `--hours/--minutes`, `--seed`,
`--small`, `--set`, `--ants`, `--out`, `--engine cs|cpp`.

## Optionen

| Option | Bedeutung |
|---|---|
| `--hours H` / `--minutes M` / `--days D` | simulierte Zeit (Standard 2 h) |
| `--snap H` | alle H Stunden Bilder + Kennzahlen (Standard: 6 Zeitpunkte) |
| `--seed N` | Zufallszahl (Standard 1). Entspricht `randomSeed` im Unity-Inspector |
| `--seeds 1,2,3` | mehrere Läufe, je Unterordner `seed_N/` + `vergleich.md` – zeigt, ob ein Muster stabil ist oder Zufall |
| `--ants N` | Koloniegröße (Ziel) |
| `--set name=wert` | beliebigen Wert des C++-Kerns ändern, mehrfach möglich. Liste aller Werte: `SimCore/build/antsim params`. An SimCore gehen nur ausdrücklich gesetzte Werte (`--set`, `--ants`, `--small`); alles andere behält den C++-Standard, nicht den alten C#-Standard |
| `--small` | kleines Terrarium 100×120×60 mm, ca. 3–4× schneller |
| `--quick` | `--small` + Bilder nur am Ende: schnellste Vorschau |
| `--images-at-end` | Kennzahlen zu jedem Zeitpunkt, Bilder nur zum letzten |
| `--jobs N` | so viele Seeds gleichzeitig (Standard: Kernzahl, 1 = nacheinander). Ergebnis identisch |
| `--profile` | Rechenzeit je Job, Auswertung und Bilder am Ende ausgeben |
| `--no-images` | nur Kennzahlen |
| `--out DIR` / `--name NAME` | Ausgabeort (Standard `Tools/ColonyLab/out/<name>/`, nicht im Git) |

Rückgabewert: `0` = ok, `3` = am Ende gibt es mindestens einen Problem-Befund (für Skripte/Vergleiche).

## Was herauskommt

```
out/<name>/
  report.md          Befunde am Ende, Verlauf-Tabelle, Tiefenverteilung, geänderte Einstellungen, Rechenzeit
  metrics.csv        alle Kennzahlen zu jedem Zeitpunkt (für eigene Auswertungen)
  timeline.png       Röntgenblick von vorne zu jedem Zeitpunkt nebeneinander
  verlauf.png        Kurven über die Zeit: Arbeiterinnen, Eier/Larven/Puppen, Nest, Kropf, satt, Fett, Futterspur
  t_<zeit>/
    umgebung_oben.png               Draufsicht: Futterspur (gelb-rot), Nest (blau), Schalen/Pflanze/Wasser mit Menge, Ameisen draußen
    overview.png     alles auf einem Blatt – das zuerst anschauen
    scheibe_vorne|links|hinten|rechts.png   Blick durch die 4 Scheiben wie im echten Terrarium
    roentgen_vorne|links|oben.png           alle Hohlräume durchleuchtet, Farbe = Lage/Tiefe
    ausguss_3d_vorne_links|hinten_rechts|oben|nah.png   3D-„Gipsabguss“ des Nests im Glaskasten
```

**Bildsprache:** Scheiben-Ansicht: Sand = Erde direkt am Glas, dunkel = Gang am Glas (je dunkler, desto tiefer reicht er
nach hinten), rot = Ameise am Glas, orange = Ameise mit Korn, blau = ruhende Ameise, weiß und größer = Königin. Röntgen von vorne: gelb = nah an der vorderen Scheibe,
blau = hinten. Röntgen von oben und 3D-Ausguss: gelb = flach, blau = tief.

## Kennzahlen aus SimCore (Vorräte, Duft, Brut, Kolonie-Uhr)

SimCore liefert über `antsim_metrics` eine Liste `name=wert` (Code: `SimCore/src/ColonyMetrics.cpp`). Gruppen: `kolonie.*`
(Kolonietag, Zeitraffer, Tageszeit), `alter.*` (Kolonietage), `vorrat.*` (Kropf, satt, hungrig, Fett innen/Sammlerin,
Wasser, Larvenfutter), `umgebung.<n>.<art>.*` (Lage und Menge jedes Gegenstands der festen Umgebung), `duft.*`
(Futterspur, Spur, Bauduft, Grabduft), `rekrutierung.*`, `brut.*` (Stücke, getragen, Tiefe), `tier.*` (Erregung, Sporen,
Ausflüge, Gedächtnis-Besuche, Heimatzone). Alle stehen in `metrics.csv` (Spalten mit Punkt), die wichtigsten in der
Übersicht und als Tabelle in `report.md`. Ein Modul fügt eigene Kennzahlen in `ColonyMetrics.cpp` an, dann erscheinen sie
ohne Änderung an ColonyLab in CSV und Bericht.

## Kennzahlen und Befunde

| Kennzahl | Bedeutung |
|---|---|
| Nestvolumen | gegrabener Raum unter der ursprünglichen Oberfläche (wie `NestVolumeJob`) |
| Tiefe max / mittel | tiefster Punkt bzw. volumengewichtete Tiefe |
| lichte Weite | je Nestzelle der kleinste Durchmesser durch sie (3 Achsen + 6 Diagonalen); Median ≈ Gangbreite |
| weite Räume | Anteil des Volumens mit lichter Weite ≥ 6 mm (Höhlen; flache Kammern fallen hier oft nicht drunter) |
| Kammern erkannt | zusammenhängende Räume ≥ 80 mm³, an jeder Stelle ≥ 4 mm hoch und waagrecht ≥ 4 mm × ≥ 8 mm (Scheibe zählt als Wand, also auch halbe Ovale am Glas) |
| Brut/Zustand | alle Zähler aus `AntStat` (Eier, Larven, Puppen, Ruhende, Grabende, Tragende, Ammen, Heimatlose, Eingesperrte); neue Zähler erscheinen automatisch im Snapshot |
| Gang-Enden / max Äste | Weg vom Eingang in 5-mm-Schalen zerlegt: Stücke ohne Fortsetzung = Enden, Stücke nebeneinander = Äste |
| längster Weg / Windung | längster Weg vom Eingang durchs Nest, geteilt durch die Tiefe |
| offen nach oben / Krater | Fläche, auf der das Nest zum Himmel offen ist, und eingesunkene Oberfläche |
| verschüttet | Anteil Hohlraum, der vom Eingang nicht erreichbar ist |
| an Scheibe / sichtbar | Anteil des Nests ≤ 2 mm von einer Seitenscheibe, sichtbare Gangfläche je Scheibe |
| Ameisen | im Nest, tragend, Verteilung nach Tiefe |
| abseits Scheibe | Anteil des Nests > 5 mm hinter jeder Seitenscheibe, dazu Abstandsbänder 0–2 / 2–5 / 5–15 / > 15 mm |
| Kammer-Vielfalt | je Kammer Volumen, breit × tief × hoch, Tiefe, an Scheibe (Tabelle im Bericht); Streuung von Volumen, Form, Höhe, Dicke, Tiefe |
| aktive Grabstellen | Haufen von frischem Grabduft (≥ 2, > 6 mm auseinander) und Anteil der größten – „gräbt immer an derselben Stelle?“; dazu neu gegrabenes Volumen und seine Streuung seit dem letzten Zeitpunkt |
| Brut | Eier/Larven/Puppen, Zahl der Brut-Haufen, Tiefe, Streuung, Wanderung des Brut-Schwerpunkts je Zeitschritt; im Bild weiß/creme/braun |
| Alter / Größe / Zustand | aus den Ameisen selbst gezählt: Jungtier/Amme/Innendienst/Außendienst (Grenzen aus `AntSettings`, falls vorhanden), klein/mittel/groß (`Ant.size`), alle `AntState`-Zustände mit Namen |

Befund-Kürzel (stabil, gut für `grep`): `[KRATER]`, `[EIN_LOCH]`, `[ZU_BREIT]`, `[UNVERZWEIGT]`, `[FLACH]`,
`[UNSICHTBAR]`, `[VERSCHUETTET]`, `[KEINE_KAMMERN]`, `[ALLES_AM_GLAS]` (< 20 % abseits), `[KAMMERN_GLEICH]`,
`[EINE_GRABSTELLE]` (> 70 % des frischen Grabdufts an ≤ 2 Stellen), `[BRUT_FEST]` (Brut ≥ 2 h als ein Haufen am selben Fleck), `[EINGESPERRT]` (> 5 % der Geschlüpften ohne Weg nach draußen), positiv `[GAENGE_OK]`, `[ZU_FRUEH]`. Die Schwellen stehen in
`Src/Patterns.cs` und sind bewusst grob – sie sollen Ausreißer wie „nur ein Loch“ sofort zeigen, nicht ein echtes Nest
benoten.

## So nutzt ein Claude-Thread das Werkzeug

1. Vorher-Lauf: `colonylab.sh run --hours 3 --seeds 1,2,3 --name vorher --images-at-end` (Kennzahlen über 3 Seeds).
   Zum schnellen Ausprobieren erst `--quick`, dann das Ergebnis im großen Terrarium bestätigen.
2. Änderung am Simulationscode oder per `--set` ausprobieren.
3. Nachher-Lauf mit denselben Seeds (`--name nachher`), `vergleich.md` beider Läufe gegenüberstellen.
4. Für den Augenschein `t_<zeit>/overview.png` mit dem Read-Werkzeug ansehen (Claude kann PNGs lesen).
5. Im PR/Bericht Seed, Aufruf und Prüfsumme nennen – dann kann jeder das Ergebnis exakt nachstellen.

## Wie es funktioniert / Pflege

- `ColonyLab.csproj` bindet den eingefrorenen C#-Kern aus `CsCore/` ein:
  `SimWorld`, `SoilSystem` + `SoilSettings` + `SoilJobs` (Sandphysik), `AntSystem` + `AntSettings` + `AntJobs`
  (Ameisenverhalten), `SimTypes`. Er wird nicht mehr weiterentwickelt; neue Regeln kommen nach `SimCore/`.
- `Stubs/UnityStubs.cs` ersetzt `NativeArray`, `IJob`, `IJobParallelFor`, `JobHandle`, Burst- und Inspector-Attribute.
  Jobs laufen sofort; `IJobParallelFor` verteilt auf alle Kerne (Ergebnis trotzdem identisch, weil Unity-Jobs pro
  Index nur ihren eigenen Eintrag schreiben).
- ColonyLab ruft `SimWorld.Step(20)` in Schritten von 1 simulierten Sekunde auf (wie Unity-Frames), damit der
  Grab-Stopp genauso oft nachgeführt wird.
- `--set` sucht den Namen zuerst in `SoilSettings`, dann in `AntSettings`.
- Unterschiede zu Unity: keine im Simulationscode. Im Editor wird pro Frame eine schwankende Zahl Ticks gerechnet,
  der Grab-Stopp also zu leicht anderen Zeitpunkten nachgeführt – deshalb kann dasselbe Seed-Nest im Editor in
  Details abweichen. Headless ist es immer bit-genau gleich.
- Alles, was ausgewertet oder gezeichnet wird, liest nur aus `Snapshot` (`Src/Snapshot.cs`). Für eine neue
  Simulationsklasse genügt ein weiterer `Snapshot.From(...)`.
