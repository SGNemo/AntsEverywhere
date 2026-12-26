# -*- coding: utf-8 -*-
"""Waldhimmel als kleines Bild für die Spiegelungen in bach_wasser.js: python3 wald_bild.py
Vorher quellen_laden.py (mossy_forest, Poly Haven, CC0). Ergebnis: out/wald.png, Wert = Wurzel(Licht / 16)."""
import os

import bpy
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
im = bpy.data.images.load(os.path.join(HERE, "quellen", "mossy_forest.hdr"))
b, h = im.size
p = np.array(im.pixels[:], np.float32).reshape(h, b, 4)[::-1, :, :3]
k = b // 1024
p = p[:h // k * k, :b // k * k].reshape(h // k, k, b // k, k, 3).mean((1, 3))
p *= .45 / np.median(p[:p.shape[0] // 2].mean(2))                    # obere Hälfte im Mittel gleich hell
Image.fromarray((np.sqrt(np.clip(p / 16, 0, 1)) * 255).astype(np.uint8)).save(os.path.join(HERE, "out", "wald.png"))
