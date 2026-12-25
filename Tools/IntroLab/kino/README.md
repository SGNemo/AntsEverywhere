# Introfilm als vorgerechneter Kinofilm

Fotorealistische Fassung des Hochzeitsflugs (66 s, 24 Bilder/s) mit Blender Cycles. Ablauf, Kamera und Bewegung kommen aus demselben
Kern wie im Spiel (`introlab ... kino`), Ameisen, Boden, Pflanzenmaterial, Glas und Licht sind eigene Film-Modelle. Spiel-Assets bleiben unberührt.

    pip install bpy scikit-image scipy opencv-python-headless matplotlib OpenEXR pillow
    cmake -S .. -B ../build && cmake --build ../build     # introlab
    python3 quellen.py                                   # Bodenscan und Himmel (Poly Haven, CC0)
    python3 modelle_laden.py 4k grass_medium_01 grass_medium_02 grass_bermuda_01 moss_01 dry_branches_medium_01 bark_debris_01
    python3 modelle_laden.py 2k weed_plant_02 dandelion_01 celandine_01 nettle_plant   # Pflanzenscans (Poly Haven, CC0)
    python3 ameise.py                                    # Körperteile der Ameisen
    python3 film3d.py EXR 0 13 --breite 960 --proben 8 --ohne tempo
    python3 schnitt.py EXR film.mp4

- Einstellungen: 0 bis 13, 13 bis 25, 25 bis 38, 38 bis 54.5, 54.5 bis 66. Immer eine ganze Einstellung je Aufruf, sonst springen die Körner.
  Aufteilen mit `--teil 0 --teile 2` (jedes zweite Bild). Fertige Bilder werden übersprungen, ein Abbruch schadet also nicht.
- `--ohne tempo` nähert weiteres Umgebungslicht an (schneller, fast gleiches Bild).
- `natur.py` baut Erdkrumen und lädt die Pflanzenscans, `film3d.py` streut sie und hält den Blick auf die Königin frei.
- `studio.py` rechnet ein Standbild einer einzelnen Ameise.
- Auf einem PC mit Grafikkarte: `film3d.py EXR 38 54.5 --breite 1920 --proben 32 --blend landung.blend` packt die Einstellung in eine Datei,
  `blender -b landung.blend -P rechnen.py -- ZIEL` rechnet sie dort (braucht nur Blender). Datei `STOPP` im Zielordner hält an.
  Datei `PAUSE` wartet, bis sie weg ist. `--schonen .5` rechnet nebenher: niedrige Priorität, Pausen zwischen den Bildern und bei Maus oder Tastatur.
- Titelbilder für Steam: `steam_motiv.py f_breit.exr 1848 1060 150 breit` (ebenso `quer` 1840 × 860, `hoch` 1496 × 1792, `sehrbreit` 3840 × 1240 als `f_hero`),
  legt das entwickelte JPG und den Freisteller der Ameise (`_held.png`) daneben. Dann `steam_grafik.py ORDNER ZIEL`: setzt den Schriftzug hinter die Ameise.
  Die Ameise kommt aus `nah.py` (Teile für extreme Nähe, nach Makrofotos); der Film benutzt dieselben Teile, den Panzer dafür macht `chitin()` in `tier.py`.
  Rechenzeit in der Cloud etwa 40 Minuten für alle vier. Zum Ausprobieren reichen 900 × 640 und 12 Proben (rund 40 Sekunden).
  Seit Fassung 9 gilt eine gemeinsame Blende (`AE_OEFFNUNG`) für Ameise und Erde: gleicher Abstand ist gleich scharf, sonst scheint die Ameise zu schweben.
  Nur der ferne Wald wird getrennt gerechnet. Die Füße suchen sich eine flache Stelle und liegen auf; `AE_LAGE=1` zeigt Tiefen und Tritte.
  Fassung 10: Kopf, Kiefer und Brust kommen aus dem Mikro-CT-Scan (`scan.py`, Nennung in `scan/QUELLE.md` ist Pflicht), Fühler und Beine aus `nah.py`.
  `AE_SCAN_OHNE=Schaft,Fuss` nimmt einzelne Teile wieder aus `nah.py`, leer nimmt alles aus dem Scan. `AE_SCAN=0` ist die Ameise aus Fassung 9.
