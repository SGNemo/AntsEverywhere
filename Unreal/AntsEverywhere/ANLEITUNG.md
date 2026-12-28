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

Oben auf **▶ Play** (grüner Pfeil) klicken. Es kommt das Startmenü, **Esc** beendet das Spiel (im Editor).

- **Hochzeitsflug**: ein Film von gut einer Minute, danach sitzt die Königin im Reagenzglas. Leertaste überspringt den Film.
- **Königin im Reagenzglas**: Schnellstart ohne Film. Zeit läuft mit 1 oder 4 Tagen je Sekunde. Sind die ersten Arbeiterinnen da,
  hält sie an: **Ins Terrarium setzen** bringt genau diese Tiere ins Terrarium.
- **Kleine Kolonie im Terrarium**: sofort loslegen.
- Häkchen **Die Kolonie kann sterben**: ohne überleben Königin und letzte Arbeiterinnen immer.

Zurück zum Startmenü geht es im Bedienfeld unter **Neustart**.

| Was | Wie |
|---|---|
| Drehen | linke Maustaste ziehen |
| Verschieben | rechte Maustaste ziehen |
| Zoomen | Mausrad. Heranzoomen zielt auf die Stelle unter dem Mauszeiger: so kommst du bis an die Scheibe |
| Seiten | **1** vorne, **2** links, **3** hinten, **4** rechts, **5** von oben, Pfeiltasten weiterdrehen |
| Zeit | **Leertaste** Pause, **+ / −** Zeitraffer (1×, 10×, 50×, 100×, 500×) |
| Zuschauen | **L** Königin und ihre Ammen, **B** Brutpflege (noch einmal drücken: zurück, Mausrad: näher und weiter). **K** läuft auf der Königin mit, **J** auf einer zufälligen Ameise |
| Duftspuren | **P** (blau = Weg, orange = Grabstelle, grün = Futterspur) |
| Röntgen | **X**: nur Gänge und Kammern, Farbe = Tiefe (orange flach, grün, blau tief) |
| Schnitt | Regler im Bedienfeld: blendet von deiner Blickseite her Erde aus |
| Gießen | Knopf im Bedienfeld oder **Shift + Linksklick** auf die Erde |
| Bedienfeld | **Tab** ein-/ausklappen, **H** Hilfe, **R** Ansicht zurücksetzen. Dort auch: Schatten, Makro-Unschärfe (von Anfang an ein, wirkt nur nah dran; Stärke: Konsole `ant.makro 0..3`), realistischer Sand an/aus, FPS |
| Neues Nest | Bedienfeld → Neustart (Koloniegröße, „Kolonie wächst", Nestlage vorne/zufällig) |

Zeitraffer: Schafft der PC das gewählte Tempo nicht, rechnet das Spiel so schnell es geht (Anzeige „Tempo").

Bildschirmfoto in hoher Auflösung: während Play die Taste **^** (links neben 1, Konsole) drücken, `HighResShot 2`
eingeben, Enter. Das Bild liegt in `Unreal\AntsEverywhere\Saved\Screenshots`.

Menü oben **AntsEverywhere → Szene neu aufbauen**: legt Materialien und Szene neu an (wenn etwas komisch aussieht).

---

### Umgebung im Terrarium
Im Terrarium stehen eine Schale mit Zuckerwasser, eine Wasserschale, ein flacher Teller mit Insektenstücken (Eiweiß) und hinten eine Pflanze für Blattläuse. Links sitzt die Lampe mit der Wärmeseite, rechts ist die feuchte Seite. Die Lampe geht nach der Tageszeit der Simulation an und aus, nachts bleibt nur wenig Zimmerlicht. Im Bedienfeld unter **Umgebung** siehst du Kolonietag, Uhrzeit, Licht, Raum- und Bodentemperatur, Vorräte und Blattläuse. Dort gibt es auch Knöpfe für die Eingriffe des Halters: Zucker und Wasser auffüllen, befeuchten, Fruchtfliege, Mehlwurm-Stück oder kleine Grille geben, Blattläuse setzen, Wärme und Raumtemperatur einstellen, Licht (Auto, an, aus, rot), stören, Winterruhe geben oder beenden, Abfall entfernen und Vorräte endlos schalten. In der festen Umgebung gehen Futter und Wasser nie aus, solange „Vorräte endlos“ an ist.

### Zweites Terrarium
Der Knopf **Anstecken (Schlauch)** im Bedienfeld verbindet ein zweites Terrarium mit dem ersten. Dieselbe Kolonie breitet sich durch den Schlauch dorthin aus. Mit der Taste **T** wechselst du zwischen erstem, zweitem und beiden Terrarien. Das zweite Terrarium bleibt bis zum Neustart der Simulation angesteckt.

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

1. Das Projekt einmal im Editor öffnen und warten, bis „Die Szene ist aufgebaut" kommt. Editor schließen.
   Ist die Szene älter als der Code, bricht der Bau gleich am Anfang mit einem Hinweis ab.
2. Im Ordner `Unreal\AntsEverywhere` Doppelklick auf **exe_bauen.bat**. Es öffnet sich ein schwarzes Fenster.
   Beim ersten Mal dauert es 20–60 Minuten (läuft mit niedriger Priorität, der PC bleibt benutzbar).
3. Fertig: im Ordner `AntsEverywhere-Spiel\Windows` neben dem Ordner `Unreal` liegt **AntsEverywhere.exe**.
   Zum Weitergeben den ganzen Ordner `Windows` kopieren, die .exe allein genügt nicht.

`exe_bauen.bat test` baut dagegen eine Testfassung nach `AntsEverywhere-Test`: Sie schreibt ein Log
(`Windows\AntsEverywhere\Saved\Logs`) und hat die Konsole. Damit findet man Fehler, die nur in der .exe auftreten.

Die Versionsnummer (Startmenü unten rechts) steht in `Config\DefaultGame.ini` bei `ProjectVersion`, vor jeder
weitergegebenen Fassung erhöhen. Programmsymbol und Startbild zeichnet `Tools/Release/symbol.py`.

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
| `ant.fleiss 20` | die 20 Ameisen mit den meisten Sammelgängen ins Log: Nummer, Zahl der Gänge, Alter, was sie gerade tun |
| `ant.kamera pflege 0.9` | schaut zu, wie Ammen die Königin belecken und füttern (Abstand in cm, 0.35 bis 1.5). Die Kamera steht still und sucht sich selbst einen Platz mit freier Sicht |
| `ant.kamera brut 0.7` | dasselbe an der Brut: bleibt bei dem Stück, das gerade beleckt oder gefüttert wird |
| `ant.intro menue` / `film 18` / `glas 30` / `einsetzen` / `aus` | Startmenü, Film ab Sekunde 18 (`film 18 halt` hält dort an), Reagenzglas nach 30 Tagen, umsetzen, beenden |
| `ant.intro sonne 9` / `himmel 2.2` / `belichtung 0.26` / `glaslampe 7` | Helligkeiten von Film und Glas einstellen |
| `ant.spiegelung 1` | Spiegelbild des Zimmers in den Scheiben (0 = aus, 2 = doppelt) |
| `ant.intro glanz 1` / `aufheller 1` | Spiegelungen auf Glas und Wasser, Aufheller gegen das Gegenlicht im Film (Faktoren) |
| `ant.anstecken`, `ant.terrarium 1`…`3` | zweites Terrarium anstecken; Kamera auf das erste, zweite oder beide |
| `ant.sprache de`, `ant.sprache en` | Sprache der sichtbaren Texte (auch im Startmenü und in den Einstellungen, beim Start `-Sprache=en`) |
| `ant.keeper` | Liste aller Eingriffe des Halters (wie die Knöpfe unter „Umgebung“) |
| `ant.keeper zucker` / `wasser` / `befeuchten` / `stoeren` / `abfall` | Frischer Honigtropfen (lockt das Nest rund 7 Minuten, kommt auch etwa alle 20 Minuten von selbst), gießen, klopfen, Abfall weg (Zahl −1 nimmt Futter/Wasser weg) |
| `ant.keeper insekt 0` / `1` / `2` / `3` | Fruchtfliege, Mehlwurm-Stück, kleine Grille, tote Grille (springt nicht weg) |
| `ant.keeper heizen 28` / `raum 24.5` | Wärmeseite unter der Lampe (0 = aus), Raum am Tag in °C |
| `ant.keeper licht 0` … `3` | Licht Auto, an, aus, rot |
| `ant.keeper winter 90` / `winter 0` | Winterruhe für so viele Tage, 0 beendet sie |
| `ant.keeper laeuse 1` / `endlos 1` | Blattläuse setzen (0 = weg), Vorräte gehen nie aus (0 = können ausgehen) |
| `ant.keeper marienkaefer 1` | Marienkäfer an die Läuse fliegen lassen (0 = verscheuchen). `ant.set habitat.beetleOn 0`: es kommt keiner mehr von selbst |
| `ant.keeper vorspulen 30` | Mit Jahreslauf: so viele Kolonietage als Bilanz vorspulen |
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
