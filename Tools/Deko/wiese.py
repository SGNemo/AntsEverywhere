# -*- coding: utf-8 -*-
"""Teile der Wiese fürs Hochzeitsflug-Intro: Gras, Löwenzahn, Wildkraut und das Rundum-Foto (Poly Haven, CC0).
  python3 quellen_laden.py && python3 wiese.py [himmel]
Ergebnis: Unreal/AntsEverywhere/Rohdaten/Wiese (gleicher Aufbau wie Rohdaten/Deko, siehe backen.py). Maße echt, 1 = 1 cm."""
import json
import os
import sys

import bpy
import numpy as np
from PIL import Image

import backen as b

b.OUT = os.path.join(b.REPO, "Unreal", "AntsEverywhere", "Rohdaten", "Wiese")
os.makedirs(b.OUT, exist_ok=True)

# Name: (Scan, Teil, Größe gegenüber echt, höchstens so viele Dreiecke, Textursatz)
TEILE = {
    "SM_Gras_Hoch_A": ("grass_medium_01", "tall_a", 0.55, 400, "gras"),
    "SM_Gras_Hoch_B": ("grass_medium_01", "tall_c", 0.60, 400, "gras"),
    "SM_Gras_Mittel_A": ("grass_medium_01", "mid_b", 0.60, 1300, "gras"),
    "SM_Gras_Mittel_B": ("grass_medium_01", "mid_c", 0.60, 1500, "gras"),
    "SM_Gras_Klein_A": ("grass_medium_01", "small_a", 0.60, 900, "gras"),
    "SM_Gras_Klein_B": ("grass_medium_01", "small_b", 0.60, 700, "gras"),
    "SM_Gras_Halm_A": ("grass_medium_01", "tiny_a", 0.55, 100, "gras"),
    "SM_Gras_Halm_B": ("grass_medium_01", "tiny_c", 0.60, 100, "gras"),
    "SM_Loewenzahn_A": ("dandelion_01", "01_b", 0.75, 9000, "loewenzahn"),
    "SM_Loewenzahn_B": ("dandelion_01", "01_d", 0.80, 2700, "loewenzahn"),
    "SM_Kraut_A": ("weed_plant_02", "02_c", 0.60, 1800, "kraut"),
}


def himmel():
    """Das Rundum-Foto als gewöhnliches Bild: x -> 2x / (1 + 2x), dann sRGB. So importiert Unreal es sicher als flache Textur,
    und der helle Himmel bleibt erhalten; das Material M_Himmel (ae_wiese.py) rechnet zurück."""
    im = bpy.data.images.load(os.path.join(b.SRC, "meadow_2.hdr"))
    w, h = im.size
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    a = a.reshape(h, w, 4)[::-1, :, :3] * 2.0
    t = np.clip(a / (1.0 + a), 0.0, 1.0)
    t = np.where(t < 0.0031308, t * 12.92, 1.055 * np.maximum(t, 1e-6) ** (1 / 2.4) - 0.055)
    Image.fromarray((t * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(os.path.join(b.OUT, "T_Wiese_Himmel.jpg"), quality=93)


b.reset()
himmel()
if "himmel" in sys.argv:
    sys.exit()
scans = {}
for name, (scan, teil, mass, dreiecke, tex) in TEILE.items():
    if scan not in scans:
        scans[scan] = b.load(scan)
    me = next(m for k, m in sorted(scans[scan].items()) if "_" + teil + "_LOD0" in k).copy()
    lo, hi = b.bounds(me)
    b.fit(me, float((hi - lo)[2]) * 100.0 * mass, (0, 0, 0), 0.02, 2, True)
    b.save(name, b.decimate(me, dreiecke), tex)
b.textures("T_Deko_gras", "grass_medium_01", 2048, 1024)
b.textures("T_Deko_loewenzahn", "dandelion_01", 2048, 1024)
b.textures("T_Deko_kraut", "weed_plant_02", 1024)
with open(os.path.join(b.OUT, "wiese.json"), "w", encoding="utf-8") as f:
    json.dump(b.manifest, f, indent=1, sort_keys=True)
