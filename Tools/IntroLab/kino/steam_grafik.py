# -*- coding: utf-8 -*-
"""Setzt aus den Bildern von steam_motiv.py die acht Grafiken für den Steam-Shop zusammen (nur Bild und Spielname, wie Steam es verlangt).
  python3 steam_grafik.py ORDNER ZIELORDNER     erwartet f_breit, f_quer, f_hoch, f_hero als .jpg und _held.png (Freisteller der Ameise)
Plakat-Aufbau: ANTS groß hinter der Ameise, EVERYWHERE davor auf der dunklen Erde. Schrift: Anton (Google Fonts, SIL Open Font License)."""
import os
import sys
import urllib.request

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HIER = os.environ.get("AE_KINO") or os.path.dirname(os.path.abspath(__file__))
QUELLE, ZIEL = sys.argv[1], sys.argv[2]
SCHRIFT = os.path.join(HIER, "quellen", "Anton.ttf")
if not os.path.exists(SCHRIFT):
    os.makedirs(os.path.dirname(SCHRIFT), exist_ok=True)
    urllib.request.urlretrieve("https://raw.githubusercontent.com/google/fonts/main/ofl/anton/Anton-Regular.ttf", SCHRIFT)
os.makedirs(ZIEL, exist_ok=True)


def stimmung(b, oben=.0, unten=.0):
    """Kontrast und Ränder: Tiefen satter, oben und unten dunkler für die Schrift"""
    a = np.asarray(b, np.float32) / 255; h, w = a.shape[:2]; y, x = np.mgrid[0:h, 0:w].astype(np.float32); y /= h; x = x / w - .5
    a = a * (1 - oben * np.clip(1 - y / .55, 0, 1) ** 1.2 - unten * np.clip((y - .62) / .38, 0, 1) ** 1.1)[..., None]
    a = a * (1 - .55 * np.clip(x * x + (y - .5) ** 2 - .12, 0, 1))[..., None]
    a = np.clip(a, 0, 1); s = a * a * (3 - 2 * a); a = a + (s - a) * .55
    l = (a @ np.array([.2126, .7152, .0722], np.float32))[..., None]
    return Image.fromarray((np.clip(l + (a - l) * 1.10, 0, 1) * 255 + .5).astype(np.uint8))


def wort(t, breite, sperrung=0.0):
    """Wort als Maske, genau breite Pixel breit"""
    f = ImageFont.truetype(SCHRIFT, 600); x = 0; m = Image.new("L", (600 * len(t), 1100), 0); d = ImageDraw.Draw(m)
    for z in t:
        d.text((x + 20, 60), z, 255, font=f); x += f.getlength(z) + sperrung * 600
    m = m.crop(m.getbbox()); return m.resize((breite, round(m.height * breite / m.width)), Image.LANCZOS)


def farbe(gr, seite=1):
    """warmes Elfenbein, auf der Lampenseite heller"""
    w, h = gr; x, y = np.linspace(0, 1, w)[None, :, None], np.linspace(0, 1, h)[:, None, None]; t = np.clip(.55 * x + .45 * y, 0, 1)
    return Image.fromarray(np.broadcast_to((1 - t) * np.array([255, 249, 235]) + t * np.array([236, 213, 172]), (h, w, 3)).astype(np.uint8))


def lege(b, m, x, y, schatten=.6, held=None):
    """Wort ins Bild; mit held steht die Ameise davor und wirft einen weichen Schatten auf die Buchstaben"""
    v = Image.new("L", b.size, 0); v.paste(m, (x, y)); r = max(2, m.height * .06)
    q = v.filter(ImageFilter.GaussianBlur(r)).point(lambda p: int(p * schatten)); o = b.copy(); o.paste((6, 7, 3), (0, 0), q)
    fl = Image.new("RGB", b.size); fl.paste(farbe(m.size), (x, y))
    if held is not None:
        s = held.filter(ImageFilter.GaussianBlur(r * .55)).point(lambda p: int(p * .55)); fl.paste((60, 42, 24), (0, 0), s)
    o.paste(fl, (0, 0), v)
    if held is not None:
        o.paste(b, (0, 0), held)
    return o


def schnitt(name, w, h, mx=.5, my=.5, br=1.0):
    """Ausschnitt mit Mitte mx, my und Breite br (Anteile) auf w x h, dazu der Freisteller"""
    q = Image.open(os.path.join(QUELLE, name + ".jpg")).convert("RGB"); g = Image.open(os.path.join(QUELLE, name + "_held.png")).getchannel("A"); W, H = q.size
    b = min(br * W, H * w / h); hh = b * h / w; x = min(max(mx * W - b / 2, 0), W - b); y = min(max(my * H - hh / 2, 0), H - hh); k = (x, y, x + b, y + hh)
    return q.resize((w, h), Image.LANCZOS, box=k), g.resize((w, h), Image.LANCZOS, box=k)


def fertig(b, *namen):
    for n in namen:
        b.save(os.path.join(ZIEL, n + ".png"), optimize=True); print(n, b.size)


def plakat(w, h, aus, b1, y1, b2, y2, sperr=.16, oben=.45, unten=.55, namen=()):
    """ANTS hinter der Ameise, EVERYWHERE unten davor"""
    b, g = schnitt(aus[0], w, h, *aus[1:]); b = stimmung(b, oben, unten); m = wort("ANTS", round(b1 * w), .03); n = wort("EVERYWHERE", round(b2 * w), sperr)
    b = lege(b, m, (w - m.width) // 2, round(y1 * h), .45, g); fertig(lege(b, n, (w - n.width) // 2, round(y2 * h) - n.height), *namen)


def seitlich(w, h, aus, b1, x, y, namen):
    """beide Wörter als Block rechts neben der Ameise"""
    b, g = schnitt(aus[0], w, h, *aus[1:]); b = stimmung(b, .2, .2); m = block(round(b1 * w))
    fertig(lege(b, m, round(x * w), round(y * h) if y is not None else (h - m.height) // 2, .7), *namen)


def block(breite):
    a, e = wort("ANTS", breite, .035), wort("EVERYWHERE", breite, .10); s = round(breite * .045)
    m = Image.new("L", (breite, a.height + s + e.height), 0); m.paste(a, (0, 0)); m.paste(e, (0, a.height + s)); return m


if __name__ == "__main__":
    plakat(1232, 706, ("f_breit", .5, 1, .92), .58, .045, .46, .978, .20, namen=("main_capsule_1232x706",))
    plakat(748, 896, ("f_hoch",), .86, .055, .86, .955, namen=("vertical_capsule_748x896",))
    plakat(600, 900, ("f_hoch",), .88, .075, .88, .950, namen=("library_capsule_600x900",))
    seitlich(920, 430, ("f_quer",), .385, .575, None, ("header_capsule_920x430", "library_header_920x430"))
    seitlich(462, 174, ("f_quer", .5, .56, 1), .37, .59, None, ("small_capsule_462x174",))
    fertig(stimmung(schnitt("f_hero", 3840, 1240)[0], .15, .25), "library_hero_3840x1240")
    m = block(1240); b = Image.new("RGBA", (1280, m.height + 40), (0, 0, 0, 0)); v = Image.new("L", b.size, 0); v.paste(m, (20, 20))
    b.paste((6, 7, 3, 255), (0, 0), v.filter(ImageFilter.GaussianBlur(9)).point(lambda p: int(p * .7))); f = Image.new("RGBA", b.size); f.paste(farbe(m.size), (20, 20)); b.paste(f, (0, 0), v); fertig(b, "library_logo_1280")
