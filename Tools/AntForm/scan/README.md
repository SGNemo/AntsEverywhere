# Ameise aus dem Mikro-CT-Scan

Schritte von den Rohdaten zu den Teilen in `Tools/IntroLab/kino/scan/` (nur nötig, um etwas neu herauszuholen; die fertigen Teile liegen dort).
Quelle, Lizenz und Pflicht-Namensnennung: `Tools/IntroLab/kino/scan/QUELLE.md`. Rohdaten (1,2 GB) nie einchecken.

`S` ist ein Arbeitsordner mit `vol.npy` (ganzes Volumen, z y x, uint8) und `halb.npy` (je 2x2x2 gemittelt, float32). Aufruf aus diesem Ordner, der Reihe nach:

1. `rohr.py S` findet die Wand des Röhrchens, `skel.py S` das Skelett der ganzen Ameise (viertel Auflösung).
2. `teil.py S NAME z0 z1 y0 y1 x0 x1 97 SCHLUSS GLATT RUNDEN` holt einen Ausschnitt in voller Feinheit (Kasten in halben Voxeln):
   `kopf 488 650 215 415 205 415 97 4 1.2 14`, `schaftR 524 640 312 394 310 494 97 3 1.0 10`, `geisselR 524 700 360 510 370 498 97 3 1.0 10`,
   `hueftA 236 344 250 420 200 400 97 3 1.0 10`, `schieneA 124 270 212 290 372 480 97 3 1.0 10`, `fussA 0 148 210 246 452 602 97 3 1.0 10`,
   `brust 276 520 256 452 196 384 97 5 1.0 14` (mit `UG=.88`).
3. `achse.py S` findet die Spiegelebene des Kopfes, danach `kopfteil.py S ZIEL/KopfA.npz .267 20` und `gliedteil.py S ZIEL`.
4. `brustteil.py S`, `brustachse.py S`, `brustfertig.py S ZIEL 0`.

Innen und außen trennt `teil.py` über Strahlen in 30 Richtungen: der Panzer hat an Mund und Gelenken offene Stellen, einfaches Füllen läuft aus.
Offen: Hinterleib (im Alkohol eingedellt) und Krallen (Scan endet davor) kommen noch aus `ameise.py` und `nah.py`.

## Kopf säubern

`python3 kopfputz.py KOPF_ROH.npz ../../IntroLab/kino/scan/KopfA.npz` macht aus der Ausgabe von `kopfteil.py` den Kopf, den Film und Steam-Bilder benutzen. Die rohe Fassung liegt im Commit 89d1c7d als `Tools/IntroLab/kino/scan/KopfA.npz`.

## Kiefer und Brust

- `python3 kieferteil.py KOPF_ROH.npz ../../IntroLab/kino/scan/KieferA.npz` löst einen beweglichen Kiefer mit allen Zähnen aus dem rohen Kopf.
- `python3 brustputz.py BRUST_ROH.npz ../../IntroLab/kino/scan/BrustA.npz` schließt und glättet die Brust (rohe Fassung im selben Commit 89d1c7d, braucht `pip install fast-simplification`).

Schnell ansehen: `AE_SCHNELL=1 AE_FENSTER=.27,.67,.02,.80 AE_KIEFER=0 AE_PROBE=1 python3 steam_motiv.py ZIEL.exr 1300 928 16 gesicht` rechnet in etwa 1,5 min nur das Gesicht. `AE_KIEFER` ist die Öffnung der Kiefer.

Fürs Spiel: `python3 ../backen.py --scan` schreibt Kopf und Kiefer nach `AntFormenScan.inl` (dort zusätzlich Hals weg, Taster und Borsten dazu). Umschalten im Spiel mit `ant.scan 0/1`, in der Vorschau mit `ANTVIS_SCAN=0` (alter Kopf). `ANTVIS_LICHT=natur` vor render.mjs gibt warmes, helles Licht von vorn wie im Spiel, Ansicht `spiel_vorn` ist die Kamera der PC-Bilder: Farben immer damit beurteilen.
Vorgabe ist 1 (Entscheidung des Nutzers vom 25.12.2026). Blinde Prüfer am 25.12.2026: erst 4 von 6 für den Kopf von Hand, nach gefüllter Mundhöhle und neuem Panzer 2 von 3 für den Scan, nach neuem Kopfschild und glatteren Kiefern (abends, drei Runden) 10 von 10 für den Scan.

Brust im Spiel: `brust()` in `../backen.py` nimmt den Rumpf aus `BrustA.npz` und setzt gleichmäßige Hüften an (`HUEFTE`, die Spitzen müssen zu `coxa` in AntPose.cpp passen). Sie steht in AntFormen.inl und gilt unabhängig von `ant.scan`. Beinlängen in `SimCore/include/antsim/AntRig.h`: hinten nach dem Scan (Schenkel 1,08 mm, Schiene 0,95 mm), vorn und Mitte geschätzt, wegen der Knie-Höhe etwas kürzer.
Eingabe für `backen.py ORDNER`: die npz-Sätze liegen in den Projektdateien (`ameisen/formen-stand-pr374/`).
