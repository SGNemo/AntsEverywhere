# -*- coding: utf-8 -*-
"""Setzt die mit bild.py gerechneten Einzelbilder zum Vorschauvideo zusammen, mit Untertiteln und Blenden wie AntIntroHud.
  python3 film.py ORDNER_JSON ORDNER_BILDER ZIEL.mp4 [BILDRATE]      (Dateinamen bild_<Sekunde>, braucht pillow und ffmpeg)"""
import glob
import json
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

JS, BI, ZIEL = sys.argv[1:4]
RATE = sys.argv[4] if len(sys.argv) > 4 else "12"
B, H = 1280, 720
FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 30)


def zeilen(d, text, breite):
    out = [""]
    for w in text.split():
        t = (out[-1] + " " + w).strip()
        if d.textlength(t, font=FONT) > breite and out[-1]:
            out.append(w)
        else:
            out[-1] = t
    return out


ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (B, H), "-r", RATE, "-i", "-",
                       "-c:v", "libx264", "-crf", "19", "-pix_fmt", "yuv420p", "-movflags", "+faststart", ZIEL], stdin=subprocess.PIPE)
fehlt = 0
for p in sorted(glob.glob(os.path.join(JS, "bild_*.json")), key=lambda p: float(os.path.basename(p)[5:-5])):
    F = json.load(open(p))
    j = os.path.join(BI, os.path.basename(p)[:-5] + ".jpg")
    if os.path.exists(j):
        im = Image.open(j).convert("RGB").resize((B, H), Image.LANCZOS)
    else:
        fehlt += F["black"] <= 0.985
        im = Image.new("RGB", (B, H))
    if F["black"] > 0:
        im = Image.blend(im, Image.new("RGB", (B, H)), min(F["black"], 1))
    if F["text"] and F["textAlpha"] > 0:
        lage = Image.new("RGBA", (B, H), (0, 0, 0, 0))
        d = ImageDraw.Draw(lage)
        zl = zeilen(d, F["text"], 1100)
        for i, z in enumerate(zl):
            d.text((B / 2, H - 70 - 40 * (len(zl) - 1 - i)), z, font=FONT, anchor="mm", fill=(255, 255, 255, int(255 * F["textAlpha"])),
                   stroke_width=2, stroke_fill=(0, 0, 0, int(170 * F["textAlpha"])))
        im = Image.alpha_composite(im.convert("RGBA"), lage).convert("RGB")
    ff.stdin.write(im.tobytes())
ff.stdin.close()
if ff.wait():
    sys.exit("ffmpeg ist gescheitert")
print(ZIEL, "fehlende Bilder:", fehlt)
