# AntsEverywhere

Ein realistisches Ameisen-Haustier: eine Kolonie der Schwarzen Wegameise (*Lasius niger*) lebt in einem kleinen 3D-Terrarium mit echtem, körnigem Boden.

Dieser Stand ist **Phase 1 – der Physik-Prototyp**: ein Erdblock aus rund 2,9 Millionen 1-mm-Körnern im Glaskasten, den man von allen 4 Seiten anschauen kann. Wie bei einer echten Kolonie gibt es zum Start eine kleine Gründungskammer der Königin; von dort graben die Ameisen nach einfachen Regeln Gänge, tragen Körner nach oben und schütten Erdhügel auf. Der Boden hat Feuchtigkeit: feucht hält er, trocken rieselt er nach und Gänge stürzen ein.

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
| Ins Innere schauen | Schieberegler **Schnitt** im Bedienfeld: blendet von der Kameraseite her Erde aus |
| Duftspuren zeigen | Taste **P** (blau = Weg nach draußen, orange = Grabstelle) |
| Zeitraffer | Knöpfe 1× / 10× / 50× / 100×, **Leertaste** = Pause |
| Gießen | Knopf **Gießen (Mitte)** oder **Shift + Linksklick** auf die Erde |
| Austrocknen | Knopf **Austrocknen** – dann siehst du, wie Gänge einstürzen |
| Mehr Ameisen | Regler **Anzahl Ameisen** (bis 10.000) und **Terrarium neu starten** |

Tipp: Stell auf **50×** und schau nach ein paar Minuten mit dem **Schnitt**-Regler ins Innere. Mit **P** siehst du, wo die Ameisen gerade graben.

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
- **Physik (zellulärer Automat):** lose Körner fallen und rutschen ab (Schüttwinkel), unterhöhlte Erde bricht abhängig von Feuchte und Stütze ein, sehr trockene Erde bröckelt an Kanten ab und rieselt nach, Wasser verteilt sich, sickert nach unten und verdunstet an der Oberfläche.
- **Ameisen:** jede Ameise einzeln, Regeln nach Studien zur Selbstorganisation beim Graben (Grab-Duft verstärkt das Graben an derselben Stelle, lieber nach unten und an Gang-Enden, Gänge so breit, dass eine Ameise durchpasst, Körner nach oben tragen und abseits des Eingangs auf festem Grund ablegen, Duftspuren mit den Fühlern auch etwas voraus riechen, draußen den Heimweg zum Nesteingang finden).
- **Leistung:** Simulation in **Burst-Jobs** auf allen CPU-Kernen, Ameisen per **GPU-Instancing**, der Erdblock in 32³-Chunks, von denen nur geänderte neu gebaut werden. Feuchte und Duftstoffe werden alle 5 simulierten Sekunden aktualisiert.
- **Code:** `Assets/AntSim/Runtime` (Simulation, Darstellung, Bedienfeld), `Assets/AntSim/Editor` (automatische Einrichtung). Alle Regel-Werte stehen in `SimTypes.cs` (`SimSettings`) und lassen sich auch im Inspector am Objekt *AntSimulation* ändern.
