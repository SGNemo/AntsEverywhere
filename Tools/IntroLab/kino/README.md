# Introfilm als vorgerechneter Kinofilm

Fotorealistische Fassung des Hochzeitsflugs (66 s, 24 Bilder/s) mit Blender Cycles. Ablauf, Kamera und Bewegung kommen aus demselben
Kern wie im Spiel (`introlab ... kino`), Ameisen, Boden, Pflanzenmaterial, Glas und Licht sind eigene Film-Modelle. Spiel-Assets bleiben unberührt.

    pip install bpy scikit-image scipy opencv-python-headless matplotlib OpenEXR pillow
    cmake -S .. -B ../build && cmake --build ../build     # introlab
    python3 quellen.py                                   # Bodenscan und Himmel (Poly Haven, CC0)
    python3 ameise.py                                    # Körperteile der Ameisen
    python3 film3d.py EXR 0 13 --breite 960 --proben 8 --ohne tempo
    python3 schnitt.py EXR film.mp4

- Einstellungen: 0 bis 13, 13 bis 25, 25 bis 38, 38 bis 54.5, 54.5 bis 66. Immer eine ganze Einstellung je Aufruf, sonst springen die Körner.
  Aufteilen mit `--teil 0 --teile 2` (jedes zweite Bild). Fertige Bilder werden übersprungen, ein Abbruch schadet also nicht.
- `--ohne tempo` nähert weiteres Umgebungslicht an (schneller, fast gleiches Bild).
- `studio.py` rechnet ein Standbild einer einzelnen Ameise.
