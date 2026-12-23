# Erd-Texturen

Fotografierte Materialien von [Poly Haven](https://polyhaven.com), Lizenz **CC0** (gemeinfrei, frei nutzbar ohne Namensnennung).

| Datei | Poly-Haven-Material | Auflösung |
|---|---|---|
| SandDetail_Albedo.jpg, SandDetail_Normal.jpg | farm_soil (Diffuse, nor_gl) | 4k |
| SandDetail_ARM.jpg | farm_soil (arm: R = AO, G = Rauheit) | 2k |
| ErdeFein_Albedo.jpg, ErdeFein_Normal.jpg | brown_mud_03 (Diffuse, nor_gl) | 2k |
| SandMacro_Albedo.jpg | sandy_gravel_02 (Diffuse) | 1k |

Gebacken von `Tools/Deko/erde_backen.py`. Trick: Ackerboden, stark verkleinert (Kachel 5 cm statt etwa 3 m): aus Erdklumpen
werden Krümel von 0,3 bis 1,5 mm. ErdeFein liegt noch einmal 4,4-mal kleiner darüber und erscheint nur in der Nahsicht.
SandMacro liefert nur großflächige Farbflecken. M_Sand (ae_aufbau.py) legt die Fotos in Weltkoordinaten von drei Seiten auf.
Bild ohne Unreal: `node Tools/Deko/boden_bild.js SZENE ZIEL`.
