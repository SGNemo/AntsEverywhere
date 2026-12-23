# -*- coding: utf-8 -*-
"""Setzt aus den Bildern von steam_motiv.py die acht Grafiken für den Steam-Shop zusammen (nur Bild und Spielname, wie Steam es verlangt).
  python3 steam_grafik.py ORDNER_MIT_JPG ZIELORDNER     erwartet f_breit.jpg, f_quer.jpg, f_hoch.jpg, f_hero.jpg (entwickeln.py)
Schrift: Outfit (Google Fonts, SIL Open Font License)."""
import os
import sys
import urllib.request

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HIER = os.path.dirname(os.path.abspath(__file__))
QUELLE, ZIEL = sys.argv[1], sys.argv[2]
SCHRIFT = os.path.join(HIER, "quellen", "Outfit.ttf")
if not os.path.exists(SCHRIFT):
    os.makedirs(os.path.dirname(SCHRIFT), exist_ok=True)
    urllib.request.urlretrieve("https://raw.githubusercontent.com/google/fonts/main/ofl/outfit/Outfit%5Bwght%5D.ttf", SCHRIFT)
os.makedirs(ZIEL, exist_ok=True)


def schriftzug(breite, zweizeilig, mitte=False, dick=650):
    """durchsichtiges Bild des Namens, genau breite Pixel breit"""
    zeilen = ["Ants", "Everywhere"] if zweizeilig else ["AntsEverywhere"]
    f = ImageFont.truetype(SCHRIFT, 400); f.set_variation_by_axes([dick])
    k = [f.getbbox(z) for z in zeilen]; w = max(b[2] - b[0] for b in k)
    ab = 360; H = ab * (len(zeilen) - 1) + 400
    m = Image.new("L", (w, H + 100), 0); d = ImageDraw.Draw(m)
    for i, (z, b) in enumerate(zip(zeilen, k)):
        d.text(((w - (b[2] - b[0])) / 2 - b[0] if mitte else -b[0], i * ab), z, 255, font=f)
    m = m.crop((0, m.getbbox()[1], w, m.getbbox()[3])); h = round(m.height * breite / w)
    m = m.resize((breite, h), Image.LANCZOS)
    v = np.linspace(0, 1, h)[:, None, None]; c = (1 - v) * np.array([255, 248, 234]) + v * np.array([247, 214, 160])
    r = Image.fromarray(np.broadcast_to(c, (h, breite, 3)).astype(np.uint8)).convert("RGBA"); r.putalpha(m)
    return r


def setze(b, s, x, y, schatten=.75):
    """Schriftzug mit weichem Schatten, damit er auch auf hellem Grund lesbar bleibt"""
    a = Image.new("L", b.size, 0); a.paste(s.getchannel("A"), (x, y)); t = s.height
    for r, k in ((t * .30, schatten * .75), (t * .045, schatten * .6)):
        q = a.filter(ImageFilter.GaussianBlur(r)).point(lambda p: int(p * k)); b.paste((14, 6, 2), (0, 0), q)
    b.paste(s, (x, y), s)
    return b


def schnitt(name, w, h, mx, my, br):
    """Ausschnitt mit Mitte mx, my (0..1) und Breite br (Anteil), auf w x h gerechnet"""
    q = Image.open(os.path.join(QUELLE, name + ".jpg")).convert("RGB"); W, H = q.size
    b = min(br * W, H * w / h); hh = b * h / w
    x = min(max(mx * W - b / 2, 0), W - b); y = min(max(my * H - hh / 2, 0), H - hh)
    return q.resize((w, h), Image.LANCZOS, box=(x, y, x + b, y + hh))


def fertig(b, name):
    b.save(os.path.join(ZIEL, name + ".png"), optimize=True); print(name, b.size)


def titel(name, w, h, aus, breite, x, y, zwei, mitte=False):
    b = schnitt(*aus[:1], w, h, *aus[1:]); s = schriftzug(round(breite * w), zwei, mitte)
    fertig(setze(b, s, round((w - s.width) / 2) if x is None else round(x * w), round(y * h)), name)


#      Datei, Größe, (Bild, Mitte x, Mitte y, Breite), Schriftbreite, x, y, zweizeilig
titel("header_capsule_920x430", 920, 430, ("f_quer", .5, .5, 1), .76, None, .08, False)
titel("library_header_920x430", 920, 430, ("f_quer", .5, .5, 1), .76, None, .08, False)
titel("small_capsule_462x174", 462, 174, ("f_breit", .44, .485, .88), .88, None, .05, False)
titel("main_capsule_1232x706", 1232, 706, ("f_breit", .44, .52, .88), .74, None, .08, False)
titel("vertical_capsule_748x896", 748, 896, ("f_hoch", .5, .5, 1), .84, None, .09, True, True)
titel("library_capsule_600x900", 600, 900, ("f_hoch", .5, .5, 1), .86, None, .10, True, True)
fertig(schnitt("f_hero", 3840, 1240, .5, .5, 1), "library_hero_3840x1240")
s = schriftzug(1240, False); b = Image.new("RGBA", (1280, s.height + 40), (0, 0, 0, 0))
a = Image.new("L", b.size, 0); a.paste(s.getchannel("A"), (20, 20)); b.paste((14, 6, 2, 255), (0, 0), a.filter(ImageFilter.GaussianBlur(7)).point(lambda p: int(p * .6)))
b.alpha_composite(s, (20, 20)); fertig(b, "library_logo_1280")
