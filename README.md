# AntsEverywhere

Ein realistisches Ameisen-Haustier: eine Kolonie der Schwarzen Wegameise (*Lasius niger*) lebt in einem kleinen 3D-Terrarium mit echtem, körnigem Boden.

Das Spiel läuft in **Unreal Engine 5.9** (Windows). Die Simulation (Sand, Ameisen, Königin, Brut, Futter) ist ein
eigener C++-Kern ohne Engine-Abhängigkeit, den die Claude-Threads auch in der Cloud ohne Unreal testen können.

| Ordner | Inhalt |
|---|---|
| `Unreal/AntsEverywhere/` | das Spiel: Unreal-Projekt, Anleitung zum Öffnen und Bauen in [`ANLEITUNG.md`](Unreal/AntsEverywhere/ANLEITUNG.md) |
| `SimCore/` | Simulations-Kern in C++ (Quelle der Regeln), Regeln für Änderungen in [`PORTING.md`](SimCore/PORTING.md) |
| `Tools/ColonyLab/` | Kolonie ohne Engine simulieren: Bilder, Kennzahlen, Befunde, Bewegungs-Filme ([`README.md`](Tools/ColonyLab/README.md)) |
| `Tools/TonLab/` | Geräusche und Musik erzeugen, Hörprobe ohne Unreal ([`README.md`](Tools/TonLab/README.md)) |
| `Tools/AntVisLab/` | Vorschau der Ameisen-Modelle ohne Unreal |

Der frühere Unity-Prototyp und der Bildtest Unity/Unreal wurden am 21.12.2026 entfernt (in der Git-Geschichte
noch vorhanden). Die Simulation ist bitgleich nach C++ übernommen.

---

## Was technisch drinsteckt (für später)

- **Engine:** Unreal Engine 5.9 (Lumen, MegaLights). Die Simulation läuft als Modul `AntSimCore`, das den Code aus `SimCore/` einbindet.
- **Boden:** 200 × 180 × 120 Zellen à 1 mm (20 × 18 × 12 cm Innenmaß, davon 12 cm Erde). Jede Zelle ist Luft, gewachsene Erde oder loses Korn und hat einen Feuchtewert. Gezeichnet wird eine glatte Oberfläche (Surface Nets) statt einzelner Würfel.
- **Physik (zellulärer Automat):** lose Körner fallen und rutschen ab (Schüttwinkel: trockener Sand ~33°, erdfeuchte Krümel 45°, Matsch wieder flach), feuchte Krümel kleben an Wänden, unterhöhlte Erde bricht abhängig von Feuchte, Stütze und Gewölbe ein (schmale Gänge tragen besser als breite Decken: bei normaler Feuchte halten Kammern bis ca. 3 cm Weite, bei trockener Erde nur schmale Gänge), sehr trockene Erde bröckelt an Kanten ab und rieselt nach. Wasser verteilt sich und sickert nur nach unten, wenn die Erde mehr hält, als sie festhalten kann. Verdunstung ist vorerst aus.
- **Kolonie:** eine **Königin** (größer, bleibt in der Brutkammer) legt regelmäßig Eier. Die **Brut** (Eier, Larven, Puppen – helle Ovale in der Brutkammer) entwickelt sich im Zeitraffer, aus jeder Puppe schlüpft eine Arbeiterin. Junge Arbeiterinnen sind **Ammen** und bleiben bei der Brut. Ältere **ruhen** in Kammern oder **graben**: Ob eine Ameise gräbt, hängt vom Platzbedarf der Kolonie und ihrer persönlichen Reizschwelle ab (Ulrich et al. 2021), Gräberinnen hören nach einer Weile von selbst wieder auf. Das Bedienfeld zeigt Brut, Ammen, Ruhende, Gräberinnen und eingeschlossene Ameisen.
- **Altersstufen und Größen:** Frisch geschlüpfte Arbeiterinnen sind **Jungtiere** (bleiben bei der Brut, graben nicht), dann **Ammen**, dann **Innendienst** (graben, ruhen), die ältesten gehen in den **Außendienst** (Futtersuche). Arbeiterinnen leben im Zeitraffer etwa 2 Stunden, danach rückt Brut nach – so gibt es auch in einer großen Kolonie immer Eier, Larven, Puppen und Jungtiere. Die ersten Arbeiterinnen (Nanitics) sind klein, später streut die Größe (±25 %). Große Arbeiterinnen tragen mehr (`capacity`, wächst mit dem Körpergewicht) und graben schneller. Das Bedienfeld zeigt, wie viele es von jeder Stufe gerade gibt und wie viele draußen sind.
- **Brut wandert:** Eier und Larven liegen bei der Königin, Puppen tragen die Ammen in eine eigene **Puppenkammer** (die tiefste fertige Kammer: in echten Lasius-niger-Nestern liegt die Brut unten). Wächst die Kolonie (ab 60 Arbeiterinnen), zieht die Königin in eine deutlich tiefere Kammer um; Ammen tragen Eier und Larven hinterher.
- **Erst tief, dann breit:** Solange das Nest noch flach ist (unter 75 % der Erdhöhe), graben die Ameisen steiler nach unten und machen kaum Seitengänge; neue Kammern entstehen eher in der Tiefe. Die Gründungskammer liegt je Nest-Nummer an einer anderen Stelle. Im Bedienfeld unter **Neustart** wählbar: **Vorne** (Standard: an oder bis 2 cm hinter der Frontscheibe, man sieht das Nest von vorne) oder **Zufaellig** (irgendwo im Erdblock oder an einer beliebigen Scheibe, realistischer, vorne aber oft wenig zu sehen).
- **Futtersuche:** Je hungriger die Kolonie, desto mehr Sammlerinnen gehen hinaus. Sie suchen draußen, riechen den Honigtropfen aus knapp 2 cm, trinken sich satt und laufen heim. Auf dem Heimweg legen sie eine **Futterspur** (grün in der Duftspur-Ansicht, P), der andere folgen. Jede Heimkehrerin regt im Nest weitere an mitzugehen (Rekrutierung, bei Hunger auch jüngere), und wer die Futterstelle kennt, geht mit leerem Kropf wieder dorthin. Im Nest wird das Futter Mund-zu-Mund weitergegeben. Das Bedienfeld zeigt, wie satt die Kolonie ist.
- **Nestbau:** Regeln nach Studien zu *Lasius niger* (Khuong 2016, Toffin 2009). Gegraben wird nur unter der Erde und fast nur an frischen Gang-Spitzen (Grab-Duft), selten entsteht aus einer alten Gangwand ein neuer Seitengang. Gänge laufen am liebsten schräg nach unten und bleiben an der Scheibe, wenn sie sie erreicht haben (deshalb sieht man das Nest von außen). In andere Gänge wird selten durchgebrochen (kein Schwamm). Gänge sind verschieden breit (große Arbeiterinnen graben breitere, jeder Abschnitt etwas anders), und ein verlassenes Gang-Ende wird oft zur Kammer statt blind zu enden. Entlang der Gänge entstehen flache, ovale **Kammern** (ca. 1,5–2,5 cm breit, 7 mm hoch), an der Scheibe als halbes Oval direkt am Glas. Eine Kammer startet klein und wird größer, wenn sie zu eng wird; ist sie fertig, bekommt sie 1–2 Ausgänge, von denen aus das Nest weiterwächst. Flache Kammern bekommen manchmal einen Ausgang nach oben: einen weiteren **Nesteingang**. So wächst das Nest in Stufen mit der Kolonie, und das Graben stoppt bei etwa 50 mm³ Nest pro Ameise.
- **Wege:** Die Ameisen kennen ihr Nest (Weg nach draußen, zur nächsten freien Kammer, zur Brut) und laufen meist den kürzesten Weg. Lose Körner im Nest werden weggeräumt, eingeschlossene Trägerinnen legen ihr Korn ab und graben sich frei. Körner werden draußen erst ab 2 cm vom Eingang abgelegt, so entsteht ein Ringwall statt eines Hügels über dem Schacht. Abgelegte Körner bekommen Bauduft (Lebensdauer ca. 1.000 s), dort wird lieber weiter abgelegt.
- **Zufall:** Jede Ameise hat etwas anderen Grabeifer, ein anderes Tempo und eine andere Reizschwelle. Jedes Nest hat eine **Nest-Nummer** (im Bedienfeld): Mit derselben Nummer (Konsole `ant.restart <nummer>`) wächst genau dasselbe Nest wieder.
- **Darstellung:** die Sandoberfläche wird aus einer leicht weichgezeichneten Dichte berechnet, so sind die 1-mm-Zellen nicht als Stufen zu sehen.
- **Leistung:** Simulation in Jobs auf allen CPU-Kernen (C++-Thread-Pool, Ergebnis trotzdem identisch), Ameisen per **Instancing** mit Detailstufen, der Erdblock in 32³-Chunks, von denen nur geänderte neu gebaut werden. Feuchte und Duftstoffe werden alle 5 simulierten Sekunden aktualisiert.
- **Code:** `SimCore/include/antsim` + `SimCore/src` (Simulation), `Unreal/AntsEverywhere/Source` (Darstellung, Kamera, Bedienfeld, Konsolenbefehle `ant.*`). Werte lassen sich in Unreal mit `ant.set <name> <wert>` ändern (`ant.list` zeigt alle), in der Cloud mit `colonylab run --set name=wert`.

### Aufbau: Sandphysik und Ameisenverhalten getrennt

| Bereich | Dateien | Inhalt |
|---|---|---|
| Sandphysik | `SoilSettings.h`, `SoilSystem`, `SoilJobs`, `SurfaceNetsJob` | Körner-Raster mit Feuchte, Rutschen/Einstürzen, Feuchte-Ausgleich, Oberfläche |
| Ameisenverhalten | `AntSettings.h`, `AntSystem`, `AntJobs`, `AntNestJobs` | Königin, Brut, Rollen, Graben/Tragen/Ablegen, Duftstoffe, Kammern, Weg-Wissen, Koloniewachstum, Grab-Stopp |
| Gemeinsam | `SimTypes.h` (Raster, Zelltypen, Schnitt), `SimWorld` (Ablauf je Tick) | |
| Laufen, Körper, Ernährung | `MotionSettings.h`, `AntMotion`, `AntRig`, `Nutrition` | Gang, Beine/Fühler, Futter teilen |
| Unreal-Hülle | `AAntTerrarium`, `UAntCreaturesComponent`, `AAntPlayerController`, `AAntCameraPawn` | Zeichnen, Kamera, Bedienfeld |

`SimWorld` braucht nichts aus Unreal: das Spiel und die Test-Werkzeuge rufen denselben Code auf (`Init(soil, ants, seed)`, `Step(ticks)`). Ablauf je Tick (0,05 s): alle 10 Ticks Höhenkarte erneuern → Ameisen → Sandphysik.

**Schnittstelle zwischen den Bereichen:**
- Ameisen **lesen** `SoilSystem.Cells`, `Moisture`, `HeightMap`, `InitialHeight` (nur lesend).
- Ameisen **verändern** den Boden nur über `SoilEdit`: `TakeGrain(zelle, out feuchte)` (Korn lösen) und `PlaceGrain(zelle, feuchte)` (loses Korn ablegen). Was danach mit dem Sand passiert (Krümel brechen ab, Rutschen, neu zeichnen), regelt die Sandphysik.
- Die Sandphysik liest **nichts** von den Ameisen.
- Gleiche Nest-Nummer + gleiche Einstellungen = genau dasselbe Nest (auch ohne Unreal).
