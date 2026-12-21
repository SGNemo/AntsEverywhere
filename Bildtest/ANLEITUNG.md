# Bildtest: Unreal 5.9 gegen Unity 6.7

Dieselbe Szene zweimal: ein echter Nestausschnitt aus unserer Simulation (4 Stunden Kolonie, rund 400 Ameisen,
Seed 1) im Glaskasten auf einem Holztisch, im Licht eines Zimmers (Fenster + Schreibtischlampe).
Einmal in **Unreal Engine 5.9** (Lumen, MegaLights) und einmal in **Unity 6.7 URP** (Surface Cache GI).
Sand, Ameisen, Licht, Kameras und Belichtung sind in beiden gleich eingestellt, damit du nur die Engine vergleichst.

Es wird nichts simuliert und nichts bewegt sich: Es geht nur ums Aussehen. Die Simulation selbst bleibt in Unity
und wird für diesen Test nicht umgebaut.

---

## 1. Paket herunterladen und entpacken

1. Lade **AntsEverywhere-Bildtest.zip** herunter (Link bekommst du von Claude im Chat).
2. Rechtsklick → **Alle extrahieren** → z. B. nach `Dokumente`. Danach gibt es den Ordner `Dokumente\Bildtest` mit
   `Daten`, `Unreal`, `Unity` und dieser Anleitung.
3. Wichtig: Die drei Ordner müssen zusammen bleiben. Beide Projekte holen sich Sand und Ameisen aus `Daten`.

Tipp: Den Ordner nicht zu tief verschachteln (Windows mag keine sehr langen Pfade). `Dokumente\Bildtest` ist ideal.

---

## 2. Unreal Engine 5.9

### Installieren (einmalig, ca. 1 Stunde, ca. 60 GB)

1. **Epic Games Launcher** herunterladen und installieren: https://store.epicgames.com/download
2. Anmelden (kostenloses Epic-Konto).
3. Links **Unreal Engine** → oben **Bibliothek** → beim gelben **+** neben „Engine-Versionen" klicken →
   Version **5.9** auswählen → **Installieren**.

### Öffnen

1. Im Ordner `Bildtest\Unreal\AntsBildtest` die Datei **AntsBildtest.uproject** doppelklicken.
   - Fragt Windows, womit sie geöffnet werden soll: **Unreal Engine** wählen.
   - Fragt Unreal nach einer Engine-Version: **5.9** wählen.
2. Beim **ersten Öffnen** dauert es lange (15–45 Minuten): Unreal übersetzt einmalig alle Shader
   (unten rechts läuft ein Zähler „Compiling Shaders"). Das passiert nur einmal.
3. Danach baut sich die Szene **von selbst** auf (Sand, Ameisen, Glas, Licht, Kameras) und speichert sie.
   Am Ende erscheint ein Fenster „Die Szene ist aufgebaut". **OK** klicken.
4. Die Ansicht zeigt jetzt die **Nahaufnahme** durch die Scheibe, an der die Kolonie am meisten gegraben hat.

### Anschauen

| Was | Wie |
|---|---|
| Andere Kamera (wie Taste 1–4 in Unity) | Menü oben **AntsEverywhere → Ansicht 1–4** |
| Um das Terrarium drehen | Links im **Outliner** auf `Sand` klicken, mit der Maus ins Bild und **F** drücken (Ansicht springt zum Sand). Dann **Alt + linke Maustaste ziehen** = drehen, **Mausrad** = näher/weiter, **Alt + rechte Maustaste ziehen** = fein zoomen |
| Frei fliegen | **rechte Maustaste halten + W A S D**. Zu schnell? Oben rechts im Bild auf das Kamera-Symbol mit der Zahl klicken und den Regler nach links ziehen |
| Wie im fertigen Spiel ansehen | oben **▶ Play** (grüner Pfeil): zeigt die Nahaufnahme. **Esc** beendet |
| Bildschirmfoto in hoher Auflösung | unten links in die Zeile **Cmd** `HighResShot 2` eingeben + Enter. Das Bild liegt danach in `Unreal\AntsBildtest\Saved\Screenshots` |
| Szene noch mal neu aufbauen | Menü oben **AntsEverywhere** → **Bildtest neu aufbauen** |

Wer die Wirkung von Lumen sehen will: im Outliner `Nachbearbeitung` anklicken → rechts in **Details** bei
„Global Illumination" die Methode von „Lumen" auf „None" stellen (und wieder zurück).

---

## 3. Unity 6.7

Unity 6.7 hast du schon (für den Prototyp). Falls nicht: Unity Hub → Installs → **Unity 6.7 (LTS)**.

### Öffnen

1. **Unity Hub** → **Projects** → **Add** → **Add project from disk**.
2. Den Ordner `Bildtest\Unity\AntsBildtestUnity` wählen (der Ordner, in dem `Assets` liegt).
3. Projekt anklicken. Fragt der Hub nach der Version: **Unity 6.7** wählen.
4. Erstes Öffnen: einige Minuten. Danach baut sich die Szene **von selbst** auf und meldet sich mit einem Fenster.
   **OK** klicken. Die Szene heißt `Terrarium` (Menü **Bildtest → Szene öffnen**, falls sie nicht offen ist).

### Surface Cache GI prüfen (einmalig, 2 Minuten)

Surface Cache GI ist Unitys neues Echtzeit-Abprall-Licht (das Gegenstück zu Lumen). Das Projekt schaltet es
selbst ein. Weil es ganz neu ist, bitte einmal nachsehen:

1. Menü **Edit → Project Settings → Graphics** → Abschnitt **Mesh Settings** → **Default Mesh Buffer Target** muss
   auf **Raw** stehen. Wenn nicht: umstellen.
2. Im Fenster **Project** unten den Ordner `Assets/Bildtest/Generiert` öffnen → **Bildtest_Renderer** anklicken →
   rechts im **Inspector** muss unter „Renderer Features" **Surface Cache Global Illumination** stehen.
   Wenn nicht: **Add Renderer Feature** → **Surface Cache Global Illumination**.
3. In derselben Liste: **Bildtest_Volume** anklicken → im Inspector muss **Surface Cache Global Illumination**
   stehen und dort **Size** angehakt sein. Wenn nicht: **Add Override** → **Lighting** →
   **Surface Cache Global Illumination**, dann Size anhaken.

### Anschauen

| Was | Wie |
|---|---|
| Starten | oben **▶ Play** |
| Kamera wechseln | Tasten **1** (Nahaufnahme), **2** (Total), **3** (Seite), **4** (Oben) |
| Drehen / Abstand | rechte Maustaste ziehen / Mausrad, **R** = zurück |
| Größer anschauen | im Game-Fenster oben „Free Aspect" auf **16:9** stellen und das Fenster maximieren (Doppelklick auf den Reiter „Game") |
| Bildschirmfoto | Windows-Taste + Shift + S |
| Szene neu aufbauen | Menü **Bildtest → Szene neu aufbauen** |

---

## 4. Was vergleichen?

Am besten beide Nahaufnahmen (Kamera 1) nebeneinander als Bildschirmfoto. Darauf achten:

- **Sand:** wirkt er wie echte, körnige Masse oder wie eine Tapete? Sieht man Tiefe in den Gängen?
- **Licht in den Gängen:** wird es in den Tunneln realistisch dunkler, hellt der Sand sich gegenseitig auf
  (Abprall-Licht, „Lumen" bzw. „Surface Cache")?
- **Schatten:** weich und an der richtigen Stelle, auch die kleinen der Ameisen?
- **Glas:** Spiegelungen des Zimmers, Glanz auf der Scheibe.
- **Ameisen:** Glanz auf dem Panzer, sehen sie wie kleine echte Tiere aus?
- **Flüssigkeit:** Läuft es ruckelfrei, wenn du die Kamera bewegst?

Schick Claude gern die zwei Bildschirmfotos und sag, welches dir besser gefällt. Danach entscheiden wir die Engine
vor der Grafik-Phase.

---

## Wenn etwas nicht klappt

- **Unreal: Fehlermeldung beim Aufbau** → Menü **Window → Output Log**, oben ins Suchfeld `Bildtest` tippen,
  Screenshot an Claude.
- **Unreal: Szene schwarz oder leer** → Menü **AntsEverywhere → Bildtest neu aufbauen**.
- **Unreal sagt „MegaLights benötigt Hardware Ray Tracing"** → Grafikkarte kann kein Raytracing. Der Test läuft
  trotzdem, nur ohne MegaLights.
- **Unreal: Sand verschwindet beim Heranfahren / große Kamera im Bild** → Unreal neu starten, dann Menü
  **AntsEverywhere → Bildtest neu aufbauen** (ab Paketstand 21.12. 16 Uhr behoben).
- **Unity Hub: „Die integrierte Render-Pipeline ist veraltet"** → harmlos, einfach schließen. Der Hub erkennt erst
  nach dem ersten Öffnen, dass das Projekt die neue Pipeline (URP) benutzt.
- **Unity: alles rosa/pink** → Menü **Bildtest → Szene neu aufbauen**. Hilft das nicht: Screenshot der Console.
- **Unity: „Ordner Daten nicht gefunden"** → Die Ordner `Daten`, `Unreal`, `Unity` müssen nebeneinander liegen.

---

## Für Entwickler: woher die Daten kommen

`Bildtest/paket_bauen.sh` (im Repo) ruft `Tools/ColonyLab/colonylab.sh export --hours 4 --seed 1` auf. Das lässt die
echte Simulation (SimWorld: Sandphysik + Ameisenverhalten + Laufen) ohne Unity laufen und schreibt:

- `Daten/sand.glb`: dieselbe Sandoberfläche wie im Unity-Prototyp (Surface Nets), UV 0 = Feuchte und lose Krümel
- `Daten/ameisen.glb`: Ameisen mit Beinen und Fühlern in ihrer echten Pose, Jungtiere, Königin, Brut, getragene Körner
- `Daten/marker_*.glb`: drei Punkte, an denen Unreal die Lage des Kastens erkennt
- `Daten/szene.json`: Maße des Kastens und die vier Kameras (Nahaufnahme sucht sich die Stelle an der vorderen
  Scheibe mit den meisten Gängen und Ameisen)

Texturen: Sand-Fotos aus `Assets/AntSim/Resources/Sand` (Poly Haven, CC0), Holz `oak_veneer_01` und Zimmer
`lebombo` (Poly Haven, CC0). Der Sand-Shader ist in beiden Engines dieselbe Rechnung (Unreal: Custom-Node in
`Unreal/AntsBildtest/Content/Python/bildtest_aufbau.py`, Unity: `Unity/.../Shaders/BildtestSand.shader`).
