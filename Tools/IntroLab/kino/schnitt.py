# -*- coding: utf-8 -*-
"""Setzt den gerechneten Film zusammen: Farben (entwickeln.py) je Einstellung, Blenden, Untertitel.
  python3 schnitt.py EXR-ORDNER ZIEL.mp4 [--breite 1280] [--ohne-text]      (braucht pillow und ffmpeg)"""
import json
import os
import subprocess
import sys
import tempfile

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

import entwickeln as E

EX, ZIEL = sys.argv[1:3]
B = int(sys.argv[sys.argv.index("--breite") + 1]) if "--breite" in sys.argv else 1280
H, RATE = B * 9 // 16, 24
TEXT = "--ohne-text" not in sys.argv
EINST = ((0, .95), (13, .85), (25, .85), (38, .85), (54.5, .85))          # Beginn in Sekunden, Belichtung
FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", B * 30 // 1280)
LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def zeilen(d, text, breite):
    out = [""]
    for w in text.split():
        t = (out[-1] + " " + w).strip()
        if d.textlength(t, font=FONT) > breite and out[-1]:
            out.append(w)
        else:
            out[-1] = t
    return out


def untertitel(im, text, a):
    lage = Image.new("RGBA", (B, H), (0, 0, 0, 0)); d = ImageDraw.Draw(lage); k = B / 1280
    zl = zeilen(d, text, 1100 * k)
    for i, z in enumerate(zl):
        d.text((B / 2, H - (70 + 40 * (len(zl) - 1 - i)) * k), z, font=FONT, anchor="mm", fill=(255, 255, 255, int(255 * a)), stroke_width=2, stroke_fill=(0, 0, 0, int(170 * a)))
    return Image.alpha_composite(im.convert("RGBA"), lage).convert("RGB")


tmp = tempfile.mkdtemp()
subprocess.run([os.path.join(LAB, "build", "introlab"), tmp, "kino", "0", "66", str(RATE)], check=True)
K = json.load(open(os.path.join(tmp, "kino.json")))
ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (B, H), "-r", str(RATE), "-i", "-",
                       "-c:v", "libx264", "-crf", "17", "-preset", "slow", "-pix_fmt", "yuv420p", "-movflags", "+faststart", ZIEL], stdin=subprocess.PIPE)
fehlt, letzt = [], np.zeros((H, B, 3), np.uint8)
for i in range(66 * RATE):
    p = os.path.join(EX, "b_%05d.exr" % i); k = K[min(i, len(K) - 1)]
    if i in (312, 1308):                         # am Schnitt steht die Schärfe ein Bild lang noch auf der alten Einstellung: das nächste Bild doppelt zeigen
        p = os.path.join(EX, "b_%05d.exr" % (i + 1))
    if os.path.exists(p):
        L = E.lesen(p)
        if L.shape[1] != B:                      # erst vergrößern, dann Korn und Schärfe in voller Auflösung
            L = np.maximum(cv2.resize(L, (B, H), interpolation=cv2.INTER_CUBIC), 0)
        letzt = E.bild(L, i, [b for s, b in EINST if s <= i / RATE + 1e-6][-1])
    else:
        fehlt.append(i)
    im = Image.fromarray(letzt)
    if k["black"] > 0:
        im = Image.blend(im, Image.new("RGB", (B, H)), min(k["black"], 1))
    if TEXT and k["text"] and k["textAlpha"] > 0:
        im = untertitel(im, k["text"], k["textAlpha"])
    ff.stdin.write(im.tobytes())
ff.stdin.close()
if ff.wait():
    sys.exit("ffmpeg ist gescheitert")
print(ZIEL, "fehlende Bilder:", len(fehlt), fehlt[:10])
