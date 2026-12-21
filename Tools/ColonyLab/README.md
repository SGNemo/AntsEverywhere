# ColonyLab – Kolonie ohne Unity simulieren und anschauen

ColonyLab lässt die Simulation aus `Assets/AntSim/Runtime` **ohne Unity** laufen (normales .NET 8, Linux/Windows/macOS),
über simulierte Stunden oder Tage, mit **festem Seed** (gleicher Aufruf = bit-genau gleiches Nest, per Prüfsumme belegt).
Es schreibt Bilder, Kennzahlen und automatische Befunde, damit man Änderungen an Grab-Regeln oder Sandphysik
bewerten kann, ohne jedes Mal den Unity-Editor zu öffnen. Gedacht für Claude-Threads in der Cloud, funktioniert aber
auch lokal.

## Schnellstart

```bash
Tools/ColonyLab/colonylab.sh run --hours 2 --seed 1 --name mein_test
```

Beim ersten Aufruf installiert `setup.sh` bei Bedarf das .NET-8-SDK (apt) und lädt die Unity.Mathematics-Quellen
nach `Tools/ColonyLab/.deps/`. Danach baut `colonylab.sh` bei jedem Aufruf inkrementell (1–3 s) – Änderungen am
Simulationscode sind also sofort drin.

Dauer: Standard-Terrarium (200×180×120 mm, bis 400 Ameisen) läuft auf 4 Kernen etwa **35× schneller als Echtzeit**
(1 simulierte Stunde ≈ 2 Minuten). `--small` (100×120×60 mm) ist deutlich schneller für schnelle Versuche.

## Optionen

| Option | Bedeutung |
|---|---|
| `--hours H` / `--minutes M` / `--days D` | simulierte Zeit (Standard 2 h) |
| `--snap H` | alle H Stunden Bilder + Kennzahlen (Standard: 6 Zeitpunkte) |
| `--seed N` | Zufallszahl (Standard 1). Entspricht `randomSeed` im Unity-Inspector |
| `--seeds 1,2,3` | mehrere Läufe, je Unterordner `seed_N/` + `vergleich.md` – zeigt, ob ein Muster stabil ist oder Zufall |
| `--ants N` | Koloniegröße (Ziel) |
| `--set name=wert` | beliebigen Wert aus `SimSettings` ändern, mehrfach möglich. Liste: `colonylab.sh params` |
| `--small` | kleines Terrarium, schneller |
| `--no-images` | nur Kennzahlen |
| `--out DIR` / `--name NAME` | Ausgabeort (Standard `Tools/ColonyLab/out/<name>/`, nicht im Git) |

Rückgabewert: `0` = ok, `3` = am Ende gibt es mindestens einen Problem-Befund (für Skripte/Vergleiche).

## Was herauskommt

```
out/<name>/
  report.md          Befunde am Ende, Verlauf-Tabelle, Tiefenverteilung, geänderte Einstellungen, Rechenzeit
  metrics.csv        alle Kennzahlen zu jedem Zeitpunkt (für eigene Auswertungen)
  timeline.png       Röntgenblick von vorne zu jedem Zeitpunkt nebeneinander
  t_<zeit>/
    overview.png     alles auf einem Blatt – das zuerst anschauen
    scheibe_vorne|links|hinten|rechts.png   Blick durch die 4 Scheiben wie im echten Terrarium
    roentgen_vorne|links|oben.png           alle Hohlräume durchleuchtet, Farbe = Lage/Tiefe
    ausguss_3d_vorne_links|hinten_rechts|oben|nah.png   3D-„Gipsabguss“ des Nests im Glaskasten
```

**Bildsprache:** Scheiben-Ansicht: Sand = Erde direkt am Glas, dunkel = Gang am Glas (je dunkler, desto tiefer reicht er
nach hinten), rot = Ameise am Glas, orange = Ameise mit Korn. Röntgen von vorne: gelb = nah an der vorderen Scheibe,
blau = hinten. Röntgen von oben und 3D-Ausguss: gelb = flach, blau = tief.

## Kennzahlen und Befunde

| Kennzahl | Bedeutung |
|---|---|
| Nestvolumen | gegrabener Raum unter der ursprünglichen Oberfläche (wie `NestVolumeJob`) |
| Tiefe max / mittel | tiefster Punkt bzw. volumengewichtete Tiefe |
| lichte Weite | je Nestzelle der kleinste Durchmesser durch sie (3 Achsen + 6 Diagonalen); Median ≈ Gangbreite |
| weite Räume | Anteil des Volumens mit lichter Weite ≥ 6 mm (Kammern oder Höhlen) |
| Gang-Enden / max Äste | Weg vom Eingang in 5-mm-Schalen zerlegt: Stücke ohne Fortsetzung = Enden, Stücke nebeneinander = Äste |
| längster Weg / Windung | längster Weg vom Eingang durchs Nest, geteilt durch die Tiefe |
| offen nach oben / Krater | Fläche, auf der das Nest zum Himmel offen ist, und eingesunkene Oberfläche |
| verschüttet | Anteil Hohlraum, der vom Eingang nicht erreichbar ist |
| an Scheibe / sichtbar | Anteil des Nests ≤ 2 mm von einer Seitenscheibe, sichtbare Gangfläche je Scheibe |
| Ameisen | im Nest, tragend, Verteilung nach Tiefe |

Befund-Kürzel (stabil, gut für `grep`): `[KRATER]`, `[EIN_LOCH]`, `[ZU_BREIT]`, `[UNVERZWEIGT]`, `[FLACH]`,
`[UNSICHTBAR]`, `[VERSCHUETTET]`, `[KEINE_KAMMERN]`, positiv `[GAENGE_OK]`, `[ZU_FRUEH]`. Die Schwellen stehen in
`Src/Patterns.cs` und sind bewusst grob – sie sollen Ausreißer wie „nur ein Loch“ sofort zeigen, nicht ein echtes Nest
benoten.

## So nutzt ein Claude-Thread das Werkzeug

1. Vorher-Lauf: `colonylab.sh run --hours 3 --seeds 1,2,3 --name vorher --no-images` (Kennzahlen über 3 Seeds).
2. Änderung am Simulationscode oder per `--set` ausprobieren.
3. Nachher-Lauf mit denselben Seeds (`--name nachher`), `vergleich.md` beider Läufe gegenüberstellen.
4. Für den Augenschein `t_<zeit>/overview.png` mit dem Read-Werkzeug ansehen (Claude kann PNGs lesen).
5. Im PR/Bericht Seed, Aufruf und Prüfsumme nennen – dann kann jeder das Ergebnis exakt nachstellen.

## Wie es funktioniert / Pflege

- `ColonyLab.csproj` bindet `SimTypes.cs`, `AntJobs.cs`, `SoilJobs.cs` direkt aus `Assets/AntSim/Runtime` ein (keine Kopie).
- `Stubs/UnityStubs.cs` ersetzt `NativeArray`, `IJob`, `IJobParallelFor`, `JobHandle`, Burst- und Inspector-Attribute.
  Jobs laufen sofort; `IJobParallelFor` verteilt auf alle Kerne (Ergebnis trotzdem identisch, weil Unity-Jobs pro
  Index nur ihren eigenen Eintrag schreiben).
- `Src/HeadlessSim.cs` ist **vorübergehend** ein Nachbau der Ablaufschleife aus `AntSimulation.cs` (Init, Gelände,
  Gründungskammer, Schlüpfen, `ScheduleTicks`, Grab-Stopp), Stand Commit `fa9005c`. Der Physik-Thread baut die
  Simulation gerade in eine Unity-freie Klasse `SimWorld` um; danach ruft ColonyLab diese direkt auf und
  `HeadlessSim.cs` entfällt. Bis dahin: Wer die Schleife in `AntSimulation.cs` ändert, zieht `HeadlessSim.cs` nach.
- Einziger gewollter Unterschied zu Unity: Gelände-Rauschen `noise.cnoise` statt `Mathf.PerlinNoise` (±5 mm
  Gelände), daher ist dasselbe Seed-Nest im Editor nicht pixelgenau gleich, aber gleich gebaut.
- Alles, was ausgewertet oder gezeichnet wird, liest nur aus `Snapshot` (`Src/Snapshot.cs`). Für eine neue
  Simulationsklasse genügt ein weiterer `Snapshot.From(...)`.
