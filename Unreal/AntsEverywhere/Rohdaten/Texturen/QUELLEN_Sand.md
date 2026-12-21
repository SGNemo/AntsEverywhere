# Sand-Texturen

Fotografierte Materialien von [Poly Haven](https://polyhaven.com), Lizenz **CC0** (gemeinfrei, frei nutzbar ohne Namensnennung).

| Datei | Poly-Haven-Material | Auflösung | Original-Größe |
|---|---|---|---|
| SandDetail_Albedo.jpg | floor_pebbles_01 (Diffuse) | 2k | 3 m × 3 m |
| SandDetail_Normal.jpg | floor_pebbles_01 (nor_gl, OpenGL) | 2k | 3 m × 3 m |
| SandDetail_ARM.jpg | floor_pebbles_01 (arm: R = AO, G = Rauheit, B = Metall) | 2k | 3 m × 3 m |
| SandMacro_Albedo.jpg | sandy_gravel_02 (Diffuse) | 1k | 2,5 m × 2,5 m |

Trick: Ein Kieselboden, stark verkleinert (Kachel 6 cm statt 3 m), sieht aus wie Sand unter der Lupe –
aus 1–2 cm großen Kieseln werden 0,1–0,4 mm große Körner. Der zweite Sand liefert nur großflächige Farbflecken.
Der Sand-Shader (früher Unity, jetzt Material M_Sand aus ae_aufbau.py) legt die Fotos in Weltkoordinaten von drei Seiten auf
(triplanar), daher gibt es keine verzogenen Stellen an schrägen Gangwänden.
