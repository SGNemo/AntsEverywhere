# AntsEverywhere

Ein realistisches Ameisen-Haustier: eine Kolonie der Schwarzen Wegameise (*Lasius niger*) lebt in einem kleinen 3D-Terrarium mit echtem, körnigem Boden.

Dieser Stand ist **Phase 1 – der Physik-Prototyp**: ein Erdblock aus rund 2,9 Millionen 1-mm-Körnern im Glaskasten, den man von allen 4 Seiten anschauen kann. Wie bei einer echten Kolonie gibt es zum Start eine kleine Gründungskammer der Königin direkt an der vorderen Scheibe; von dort graben die Ameisen nach gemessenen Regeln für *Lasius niger* verzweigte, etwa 3 mm breite Gänge, tragen Körner nach oben und schütten Erdhügel auf. Sie hören auf zu graben, wenn das Nest groß genug für die Kolonie ist. Der Boden ist überall gleich feucht (Nass/Trocken kommt in einem späteren Schritt); feuchter Sand hält Gänge, trockener rieselt nach.

---

## So startest du den Prototyp (ohne Programmierkenntnisse)

### 1. Unity installieren (einmalig, ca. 20–40 Minuten)

1. Lade den **Unity Hub** herunter: https://unity.com/download und installiere ihn.
2. Öffne den Unity Hub und melde dich an (kostenloses Unity-Konto; die Lizenz "Personal" ist gratis).
3. Links auf **Installs** → **Install Editor** → bei **Unity 6.7 (LTS)** auf **Install** klicken.
   - Wenn eine Auswahl an Modulen erscheint: **Windows Build Support** anhaken (ist meist schon dabei). Alles andere kannst du weglassen.

### 2. Projekt herunterladen

1. Auf GitHub oben auf den grünen Knopf **Code** → **Download ZIP** klicken.
2. Die ZIP-Datei entpacken, z. B. nach `Dokumente`. Den entpackten Ordner (heißt z. B. `AntsEverywhere-main`) am besten in `AntsEverywhere` umbenennen.

### 3. Projekt öffnen

1. Im Unity Hub links auf **Projects** → oben rechts **Add** → **Add project from disk**.
2. Den entpackten Ordner `AntsEverywhere` auswählen (der Ordner, in dem `Assets` und `Packages` liegen).
3. Das Projekt in der Liste anklicken.
   - Fragt der Hub nach der Editor-Version, wähle die installierte **Unity 6.7** aus und bestätige.
4. Das erste Öffnen dauert einige Minuten (Unity lädt Pakete und bereitet alles vor).
5. Danach richtet sich das Projekt **automatisch ein**: Grafik (URP), Materialien und die Szene **Terrarium** werden angelegt und geöffnet.

### 4. Starten

Oben in der Mitte des Unity-Fensters auf **▶ (Play)** klicken. Nochmal klicken beendet den Test.

---

## Bedienung

| Was | Wie |
|---|---|
| Terrarium drehen | Maus mit linker oder rechter Taste ziehen |
| Zoomen | Mausrad |
| Verschieben | mittlere Maustaste ziehen |
| Vor eine Scheibe springen | Tasten **1–4** oder Pfeil links/rechts (Vorne, Links, Hinten, Rechts) |
| Von oben schauen | Taste **5** oder Knopf **5 Oben** |
| Ins Innere schauen | Schieberegler **Schnitt** im Bedienfeld: blendet von der Kameraseite her Erde aus. In der Ansicht von oben ist das ein waagerechter Schnitt in der gewählten Tiefe |
| Duftspuren zeigen | Taste **P** (blau = Weg nach draußen, orange = Grabstelle) |
| Zeitraffer | Knöpfe 1× / 10× / 50× / 100×, **Leertaste** = Pause |
| Gießen | Knopf **Gießen (Mitte)** oder **Shift + Linksklick** auf die Erde |
| Austrocknen | Knopf **Austrocknen** – dann siehst du, wie Gänge einstürzen |
| Koloniegröße | Regler **Koloniegröße** (bis 10.000) und **Terrarium neu starten**. Mit **Kolonie wächst** startet sie mit 20 Arbeiterinnen und wächst nach und nach – das Nest wird in Stufen größer |

Tipp: Stell auf **100×** und schau nach ein paar Minuten mit dem **Schnitt**-Regler ins Innere. Mit **P** siehst du, wo die Ameisen gerade graben.

---

## Als Windows-Programm (.exe) bauen

1. In Unity oben im Menü **File** → **Build Profiles**.
2. Links **Windows** auswählen (falls nötig auf **Switch Platform** klicken).
3. **Build** klicken und einen leeren Ordner wählen, z. B. `Dokumente\AntsEverywhere-Build`.
4. In diesem Ordner liegt danach `AntsEverywhere.exe` – Doppelklick startet den Prototyp.

---

## Wenn etwas nicht klappt

- **Alles ist rosa/pink:** Menü **AntSim** → **Projekt einrichten** klicken, dann erneut Play.
- **Die Szene ist leer / nichts passiert:** Menü **AntSim** → **Terrarium-Szene öffnen**, dann Play. (Der Prototyp startet auch in einer leeren Szene von selbst.)
- **Rote Fehlermeldungen unten in der "Console":** Screenshot machen und an Claude schicken.

---

## Was technisch drinsteckt (für später)

- **Engine:** Unity 6.7 LTS mit **URP** (Universal Render Pipeline). Unity hat HDRP 2026 auf reine Wartung gesetzt und empfiehlt URP für neue Projekte; URP bekommt die neuen Grafik-Features (Echtzeit-GI, Reflexionen, physikalischer Himmel).
- **Boden:** 200 × 180 × 120 Zellen à 1 mm (20 × 18 × 12 cm Innenmaß, davon 12 cm Erde). Jede Zelle ist Luft, gewachsene Erde oder loses Korn und hat einen Feuchtewert. Gezeichnet wird eine glatte Oberfläche (Surface Nets) statt einzelner Würfel.
- **Physik (zellulärer Automat):** lose Körner fallen und rutschen ab (Schüttwinkel: trockener Sand ~33°, erdfeuchte Krümel 45°, Matsch wieder flach), feuchte Krümel kleben an Wänden, unterhöhlte Erde bricht abhängig von Feuchte, Stütze und Gewölbe ein (schmale Gänge tragen besser als breite Decken: bei normaler Feuchte halten Kammern bis ca. 3 cm Weite, bei trockener Erde nur schmale Gänge), sehr trockene Erde bröckelt an Kanten ab und rieselt nach. Wasser verteilt sich und sickert nur nach unten, wenn die Erde mehr hält, als sie festhalten kann. Verdunstung ist vorerst aus.
- **Ameisen:** jede Ameise einzeln, Regeln nach Studien zu *Lasius niger* (Khuong 2016, Toffin 2009): gegraben wird nur unter der Erde und fast nur direkt vor dem Kopf an engen Gang-Enden, Gedränge bremst das Graben (so verzweigen sich Gänge), Grab-Duft verstärkt das Graben an derselben Stelle, nahe der Scheibe wird lieber gegraben (deshalb sieht man die Gänge von außen), und das Graben stoppt bei etwa 50 mm³ Nest pro Ameise. Entlang der Gänge werden flache Kammern (Lagerräume, Brutkammern) angelegt, mindestens 2 cm voneinander entfernt. Die Kolonie wächst: neue Arbeiterinnen schlüpfen in der Gründungskammer, und das Nest wird mit ihnen größer. Abgelegte Körner bekommen Bauduft (Lebensdauer ca. 1.000 s), dort wird lieber weiter abgelegt – so entstehen Erdhügel. Jede Ameise hat etwas anderen Grabeifer und ein etwas anderes Tempo (±15 %). Jedes Nest hat eine **Nest-Nummer** (im Bedienfeld): Trägt man sie im Inspector unter *randomSeed* ein, wächst genau dasselbe Nest wieder; 0 bedeutet jedes Mal ein neues. Körner werden nach oben getragen und abseits des Eingangs abgelegt, Duftspuren riechen die Ameisen mit den Fühlern auch etwas voraus, draußen finden sie den Heimweg zum Nesteingang.
- **Darstellung:** die Sandoberfläche wird aus einer leicht weichgezeichneten Dichte berechnet, so sind die 1-mm-Zellen nicht als Stufen zu sehen.
- **Leistung:** Simulation in **Burst-Jobs** auf allen CPU-Kernen, Ameisen per **GPU-Instancing**, der Erdblock in 32³-Chunks, von denen nur geänderte neu gebaut werden. Feuchte und Duftstoffe werden alle 5 simulierten Sekunden aktualisiert.
- **Code:** `Assets/AntSim/Runtime` (Simulation, Darstellung, Bedienfeld), `Assets/AntSim/Editor` (automatische Einrichtung). Die Werte lassen sich im Inspector am Objekt *AntSimulation* ändern: *Soil Settings* (Erdblock, Sandphysik), *Ant Settings* (Verhalten) und *Random Seed* (Nest-Nummer).

### Aufbau: Sandphysik und Ameisenverhalten getrennt

| Bereich | Dateien | Inhalt |
|---|---|---|
| Sandphysik | `SoilSettings.cs`, `SoilSystem.cs`, `SoilJobs.cs`, `SurfaceNetsJob.cs` | Körner-Raster mit Feuchte, Rutschen/Einstürzen, Feuchte-Ausgleich, Oberfläche |
| Ameisenverhalten | `AntSettings.cs`, `AntSystem.cs`, `AntJobs.cs` | Ameisen, Graben/Tragen/Ablegen, Duftstoffe, Kammern, Koloniewachstum, Grab-Stopp |
| Gemeinsam | `SimTypes.cs` (Raster, Zelltypen, Schnitt), `SimWorld.cs` (Ablauf je Tick) | |
| Unity-Hülle | `AntSimulation.cs`, `AntHud.cs`, `RenderJobs.cs`, `TerrariumCamera.cs`, `MeshFactory.cs`, `SimMaterials.cs` | Zeichnen, Kamera, Bedienfeld |

`SimWorld` braucht nichts aus UnityEngine: Unity und Test-Werkzeuge ohne Unity rufen denselben Code auf (`Init(soil, ants, seed)`, `Step(ticks)`). Ablauf je Tick (0,05 s): alle 10 Ticks Höhenkarte erneuern → Ameisen → Sandphysik.

**Schnittstelle zwischen den Bereichen:**
- Ameisen **lesen** `SoilSystem.Cells`, `Moisture`, `HeightMap`, `InitialHeight` (nur lesend).
- Ameisen **verändern** den Boden nur über `SoilEdit`: `TakeGrain(zelle, out feuchte)` (Korn lösen) und `PlaceGrain(zelle, feuchte)` (loses Korn ablegen). Was danach mit dem Sand passiert (Krümel brechen ab, Rutschen, neu zeichnen), regelt die Sandphysik.
- Die Sandphysik liest **nichts** von den Ameisen.
- Gleiche Nest-Nummer + gleiche Einstellungen = genau dasselbe Nest (auch ohne Unity).
