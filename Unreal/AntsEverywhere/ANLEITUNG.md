# AntsEverywhere in Unreal 5.9 – Anleitung

Das ist das eigentliche Spiel in Unreal: Die Simulation (Sand, Ameisen, Königin, Brut, Futter) läuft **live**
im Terrarium. Beim ersten Öffnen richtet sich das Projekt selbst ein (Materialien, Licht, Szene).

Du brauchst (hast du schon vom Bildtest):
- **Unreal Engine 5.9** (Epic Games Launcher)
- **Visual Studio 2022** mit „Spieleentwicklung mit C++" und Windows SDK 10.0.26100.
  Wichtig: Visual Studio **2022**, nicht 2026. Unreal übersetzt damit den C++-Teil (die Simulation).

---

## 1. Herunterladen und entpacken

1. Lade **AntsEverywhere-Unreal.zip** herunter (Link bekommst du von Claude im Chat).
2. Rechtsklick → **Alle extrahieren** → am besten nach `C:\AntsEverywhere` (kurzer Pfad, Windows mag keine langen).
3. Danach gibt es `C:\AntsEverywhere\Unreal\AntsEverywhere` und `C:\AntsEverywhere\SimCore`.
   Die beiden Ordner müssen so nebeneinander bleiben: Das Spiel holt sich die Simulation aus `SimCore`.

**Neue Version?** Unreal schließen, neue ZIP an dieselbe Stelle entpacken und „Dateien ersetzen" wählen.
Deine Szene baut sich dann bei Bedarf von selbst neu auf.

---

## 2. Öffnen (beim ersten Mal ca. 20–45 Minuten)

1. Doppelklick auf `Unreal\AntsEverywhere\AntsEverywhere.uproject`.
   - Fragt Windows, womit: **Unreal Engine** wählen. Fragt Unreal nach der Version: **5.9**.
2. Es kommt die Frage **„The following modules are missing or built with a different engine version …
   Would you like to rebuild them now?"** → **Ja / Yes**.
   Unreal übersetzt jetzt den C++-Teil mit Visual Studio (einige Minuten, es ist kein Fenster zu sehen).
   - Kommt **„… could not be compiled. Try rebuilding from source manually."**: Bitte im Ordner
     `Unreal\AntsEverywhere\Saved\Logs` die neueste Datei an Claude schicken (oder einen Screenshot).
3. Danach übersetzt Unreal einmalig die Shader (unten rechts „Compiling Shaders", 15–45 Minuten).
4. Dann baut sich die Szene **von selbst** auf (Materialien, Licht, Zimmer, Terrarium) und speichert sie.
   Am Ende kommt ein Fenster „Die Szene ist aufgebaut". **OK** klicken.

Im Editor-Bild siehst du zunächst nur Licht und Zimmer: Sand und Ameisen entstehen erst, wenn das Spiel läuft.

---

## 3. Spielen

Oben auf **▶ Play** (grüner Pfeil) klicken. Das Terrarium startet, die Königin gründet ihr Nest, die Ameisen
graben live. **Esc** beendet.

| Was | Wie |
|---|---|
| Drehen | linke Maustaste ziehen |
| Verschieben | rechte Maustaste ziehen |
| Zoomen | Mausrad. Heranzoomen zielt auf die Stelle unter dem Mauszeiger: so kommst du bis an die Scheibe |
| Seiten | **1** vorne, **2** links, **3** hinten, **4** rechts, **5** von oben, Pfeiltasten weiterdrehen |
| Zeit | **Leertaste** Pause, **+ / −** Zeitraffer (1×, 10×, 50×, 100×, 500×) |
| Duftspuren | **P** (blau = Weg, orange = Grabstelle, grün = Futterspur) |
| Röntgen | **X**: nur Gänge und Kammern, Farbe = Tiefe (orange flach, grün, blau tief) |
| Schnitt | Regler im Bedienfeld: blendet von deiner Blickseite her Erde aus |
| Gießen | Knopf im Bedienfeld oder **Shift + Linksklick** auf die Erde |
| Bedienfeld | **Tab** ein-/ausklappen, **H** Hilfe, **R** Ansicht zurücksetzen. Dort auch: Schatten, Makro-Unschärfe, realistischer Sand an/aus, FPS |
| Neues Nest | Bedienfeld → Neustart (Koloniegröße, „Kolonie wächst", Nestlage vorne/zufällig) |

Zeitraffer: Schafft der PC das gewählte Tempo nicht, rechnet das Spiel so schnell es geht (Anzeige „Tempo").

Bildschirmfoto in hoher Auflösung: während Play die Taste **^** (links neben 1, Konsole) drücken, `HighResShot 2`
eingeben, Enter. Das Bild liegt in `Unreal\AntsEverywhere\Saved\Screenshots`.

Menü oben **AntsEverywhere → Szene neu aufbauen**: legt Materialien und Szene neu an (wenn etwas komisch aussieht).

---

### Umgebung im Terrarium
Im Terrarium stehen eine Schale mit Zuckerwasser, eine Wasserschale, ein Stück Insekt (Eiweiß) und hinten eine Pflanze für Blattläuse. Rechts außen an der Scheibe sitzt eine Heizmatte (Wärmeseite). Die Lampe geht nach der Tageszeit der Simulation an und aus, nachts bleibt nur wenig Zimmerlicht. Im Bedienfeld unter **Umgebung** siehst du Kolonietag, Uhrzeit, Temperatur und Vorräte. Dort gibt es auch Knöpfe für die Eingriffe des Halters: Zucker auffüllen, Insekt geben, Wasser, Heizen, Befeuchten, Stören, Winterruhe und Abfall entfernen. Futter und Wasser gehen in der festen Umgebung nie aus.

## 4. Claude den Editor steuern lassen (Unreal MCP)

Unreal 5.9 hat eine eingebaute Schnittstelle für KI-Helfer („Unreal MCP"). Damit kann Claude auf deinem PC den
Editor bedienen: Szene ansehen, Bildschirmfotos machen, Einstellungen ändern, Fehler selbst finden. Das spart dir
viele Screenshots. Einmal einrichten:

1. Im Editor oben **Edit → Plugins**. Ins Suchfeld **Unreal MCP** eingeben → Haken muss gesetzt sein.
2. Ins Suchfeld **All Toolsets** eingeben → **Haken setzen** (ohne das hat Claude keine Werkzeuge).
3. Unreal fragt nach einem Neustart → **Restart Now**.
4. Nach dem Neustart oben Menü **AntsEverywhere → Claude-Verbindung einrichten (MCP)**.
   Es erscheint „Fertig. Die Datei .mcp.json liegt im Projektordner".
5. Sag Claude im Chat Bescheid: „MCP ist eingerichtet". Claude startet dann auf deinem PC eine
   Remote-Control-Sitzung im Ordner `C:\AntsEverywhere` (du bekommst eine Freigabe-Frage, einmal bestätigen).
   Solange Unreal offen ist, kann Claude dann im Editor arbeiten.

Gut zu wissen:
- Die Verbindung geht nur auf deinem eigenen PC (Adresse `http://127.0.0.1:8000/mcp`), nicht übers Internet.
- Das Plugin ist noch „experimentell". Ein Auftrag an den Editor darf höchstens 2 Minuten dauern.
- Nur ein Claude gleichzeitig pro geöffnetem Editor.

---

## 4b. Als eigenes Spiel (.exe) bauen

1. Das Projekt vorher einmal im Editor geöffnet haben (dann sind Materialien und Szene angelegt), Editor schließen.
2. Im Ordner `Unreal\AntsEverywhere` Doppelklick auf **exe_bauen.bat**. Es öffnet sich ein schwarzes Fenster.
   Beim ersten Mal dauert es 20–60 Minuten (läuft mit niedriger Priorität, der PC bleibt benutzbar).
3. Fertig: im Ordner `AntsEverywhere-Spiel\Windows` neben dem Ordner `Unreal` liegt **AntsEverywhere.exe**.
   Den Ordner `AntsEverywhere-Spiel` kannst du überallhin kopieren. Selbst-Update kommt später.

Liegt Unreal nicht unter `G:\UnrealEngine\UE_5.9`, oben in `exe_bauen.bat` die Zeile `set "UE=..."` anpassen.

## 4c. Konsolenbefehle (für Claude und zum Tüfteln)

Während Play: Taste **^** drücken (oder unten im Editor die Zeile **Cmd**), Befehl eingeben, Enter.
Antworten stehen im **Output Log** (Zeilen mit `LogAnt`).

| Befehl | Was |
|---|---|
| `ant.set digChance 0.0002` | Simulationswert ändern (Namen wie in der Simulation), wirkt sofort und bleibt bei Neustarts |
| `ant.get digChance`, `ant.list` | einen Wert / alle Werte zeigen |
| `ant.overrides` / `ant.reset` | geänderte Werte zeigen / alles zurück auf Standard |
| `ant.restart 42` | neu starten mit Nest-Nummer 42 (ohne Zahl: zufällig) |
| `ant.speed 100`, `ant.pause` | Zeitraffer, Pause |
| `ant.view 0`…`4`, `ant.xray`, `ant.pher` | Seite/oben, Röntgen, Duftspuren |
| `ant.status` | Kennzahlen der Kolonie ins Log |
| `ant.keeper zucker` / `insekt` / `wasser` / `befeuchten` / `heizen 25` / `stoeren` / `winter` / `abfall` | Eingriffe des Halters (wie die Knöpfe unter „Umgebung“) |
| `ant.habitat` | Kolonietag, Uhrzeit, Temperatur und Vorräte ins Log |
| `ant.daynight 0` oder `1` | Lampe bleibt an (0) oder folgt der Tageszeit (1) |

Größe des Terrariums, Anzahl Ameisen und Nestlage wirken erst nach `ant.restart`.

## 5. Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| „could not be compiled" beim Öffnen | Visual Studio 2022 mit „Spieleentwicklung mit C++" installiert? Log aus `Saved\Logs` an Claude |
| Sand ist einfarbig grau/braun | Menü **AntsEverywhere → Szene neu aufbauen**, dann Play |
| Fenster „Beim Aufbau ist etwas schiefgegangen" | Unten **Output Log** öffnen, nach `[AntsEverywhere]` suchen, Screenshot an Claude |
| Ruckelt | Bedienfeld: Zeitraffer kleiner stellen; Duftspuren (P) aus |

## Ameisen ansehen (Lebewesen-Darstellung)

Die Ameisen, die Königin, die Brut, die Honigtropfen und die getragenen Krümel zeichnet die Komponente
„Lebewesen“ im Terrarium-Actor (C++: `UAntCreaturesComponent`, Ordner `Source/.../Ants`).

1. Projekt wie oben bauen und öffnen. Beim ersten Öffnen legt der Editor die drei Ameisen-Materialien an
   (`M_AmeisePanzer`, `M_AmeiseBrut`, `M_AmeiseHonig` in `/Game/AntsEverywhere/Materialien`).
2. Play drücken und mit der Kamera nah an die Scheibe fahren. Unter ca. 14 cm siehst du Beine im Dreifußgang,
   geknickte Fühler, Kiefer, Krümel im Maul und den dicken Hinterleib satter Ameisen. Weiter weg wird jede Ameise
   ein einziges Modell, ganz weit weg ein sehr einfaches.
3. Einstellungen im Details-Fenster unter „Lebewesen“: `DetailDistance`, `MaxDetailed`, `FarDistance`, Schatten.
4. Falls die Ameisen „von innen“ aussehen (Flächen falsch herum): Haken bei `bFlipWinding` setzen und Bescheid geben.
