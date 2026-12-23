# Herkunft und Lizenzen von Ton und Musik

Alles hier darf im Spiel verkauft werden und im öffentlichen Repo liegen, bei `M_Moos` ist der Verkauf noch zu bestätigen. Fremde Aufnahmen sind nicht enthalten; ein Stück
stammt aus einer Musik-KI, siehe Tabelle.

| Dateien | Herkunft |
|---|---|
| `S_*` (alle Geräusche) | Vollständig gerechnet von `Tools/TonLab/klaenge.py`, keine Aufnahmen, keine fremden Rechte. |
| `M_Moos` ("Sunlight on Moss") | Vom Projektinhaber mit einer Musik-KI von Google erzeugt (C2PA-Signatur von Google in der Originaldatei, dazu das unhörbare Wasserzeichen SynthID). Laut Google (flowmusic.app/pricing, Gemini API Additional Terms, gelesen am 23.12.2026) beansprucht Google kein Eigentum an den erzeugten Stücken, verantwortlich für die Nutzung ist der Ersteller. Erzeugt in der Gemini-App; deren Hilfeseite erlaubt Teilen, sagt zum Verkauf nichts. VOR DEM VERKAUF bestätigen oder ersetzen (Entscheidung des Projektinhabers, 23.12.2026). Hier nur leiser gestellt und als OGG gespeichert. |
| alle anderen `M_*` (Musik) | Für dieses Spiel geschrieben, Noten in `Tools/TonLab/musik.py`. Gespielt mit der Klangbank MuseScore_General_HQ 0.2.1 (MIT). |

Verwendete Instrumente der Klangbank laut deren Quellenliste: Klavier "Splendid Grand" (Public Domain), Streicher (gestrichen und gezupft) aus
VSCO 2 Community Edition (CC0), Harfe, Flöte, Hörner, Glockenspiel, Pauke und Becken aus Fluid (R3) GM (MIT), Klangfläche "Warm Pad" (MIT). Die Klangbank selbst liegt nicht im Repo.

## Lizenztext der Klangbank (MIT)

MuseScore_General_HQ: Copyright © 2018-2021 S. Christian Collins
Fluid (R3) Mono GM: Copyright © 2014-2017 Michael Cowgill
Fluid (R3) GM: Copyright © 2000-2002, 2008 Frank Wen

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
