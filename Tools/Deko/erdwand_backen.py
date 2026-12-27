# -*- coding: utf-8 -*-
"""Backt die Erdwand der Umgebung Natur: ein Bodenprofil aus echten Foto-Scans (Poly Haven, CC0), Farbe und Relief aus denselben Bildern.
Von oben nach unten: Streu und Wurzelfilz, dunkler Humus in Zungen, ockerbrauner Unterboden mit Steinen, eine Steinlage, blasser
steiniger Untergrund. Breite 64 cm (nahtlos), Tiefe 48 cm unter der Oberfläche.
Schreibt Rohdaten/Texturen/Erdwand_{Farbe,Normal,ARH}.jpg (A = Fugenschatten, R = Rauheit, H = Höhe) und die Höhen für das Netz
(Deko/ErdwandHoehe.inc, 1 mm je Wert). Vorher quellen_laden.py. Aufruf: python3 erdwand_backen.py [Bildpunkte je cm, sonst 64]"""
import os
import sys

import numpy as np
from PIL import Image

HIER = os.path.dirname(os.path.abspath(__file__))
UE = os.path.join(HIER, "..", "..", "Unreal", "AntsEverywhere")
PX = int(sys.argv[1]) if len(sys.argv) > 1 else 64
BREIT, TIEF = 64, 48                      # cm
W, H = BREIT * PX, TIEF * PX
HUB = 1.6                                 # cm zwischen tiefster und höchster Stelle der Höhenkarte
Image.MAX_IMAGE_PIXELS = None


def weich(a, cm):
    """Gauß, waagrecht über die Naht hinweg, senkrecht gespiegelt."""
    b = np.concatenate([a, a[::-1]], 0)
    fy, fx = np.fft.fftfreq(b.shape[0]), np.fft.rfftfreq(b.shape[1])
    s = cm * PX
    g = np.exp(-2 * (np.pi * s) ** 2 * (fy[:, None] ** 2 + fx[None, :] ** 2))
    return np.fft.irfft2(np.fft.rfft2(b) * g, b.shape)[:a.shape[0]].astype(np.float32)


def rauschen(saat, cm, form=(1.0, 1.0)):
    """Weiches Rauschen mit Standardabweichung 1, nahtlos; form = Streckung (senkrecht, waagrecht)."""
    r = np.random.default_rng(saat)
    n = r.standard_normal((2 * H // 8, W // 8)).astype(np.float32)
    fy, fx = np.fft.fftfreq(n.shape[0]) * 8 ** -1, np.fft.rfftfreq(n.shape[1]) * 8 ** -1
    s = cm * PX
    g = np.exp(-2 * (np.pi * s) ** 2 * ((fy[:, None] * form[0]) ** 2 + (fx[None, :] * form[1]) ** 2))
    f = np.fft.irfft2(np.fft.rfft2(n) * g, n.shape)[:H // 8].astype(np.float32)
    f = (f - f.mean()) / f.std()
    return np.asarray(Image.fromarray(f).resize((W, H), Image.BICUBIC))


def scan(name, kachel, dx=0.0, dy=0.0, spiegel=False, hell=0.0):
    """Farbe (linear), Höhe (Standardabweichung 1, ohne große Beulen), Rauheit eines Scans, auf kachel cm verkleinert und gekachelt."""
    d = os.path.join(HIER, "quellen", name, "textures", name)
    n = int(round(kachel * PX))
    f = np.asarray(Image.open(d + "_diff_4k.jpg").convert("RGB").resize((n, n), Image.LANCZOS), np.float32) / 255.0
    h = Image.open(d + "_disp_4k.png")
    h = np.asarray(h.convert("I") if h.mode != "I;16" else h, np.float32)
    h = h if h.ndim == 2 else h[..., 0]
    h = np.asarray(Image.fromarray(h).resize((n, n), Image.LANCZOS))
    gruen = np.clip((f[..., 1] - np.maximum(f[..., 0], f[..., 2])) * 12.0, 0, 1)[..., None]      # Halme aus dem Foto braun
    f = f * (1 - gruen) + gruen * f.mean(-1, keepdims=True) * np.array([1.05, 0.78, 0.52], np.float32)
    r = np.asarray(Image.open(d + "_rough_4k.jpg").convert("L").resize((n, n), Image.LANCZOS), np.float32) / 255.0
    ix = (np.arange(W) + int(dx * PX)) % n
    iy = (np.arange(H) + int(dy * PX)) % n
    if spiegel:
        ix = n - 1 - ix
    f, h, r = (x[iy][:, ix] for x in (f, h, r))
    h = (h - h.mean()) / h.std()
    return f ** 2.2, h, r


def ton(f, ziel, erhalten=0.62, glatt=9.0):
    """Mittlere Farbe auf ziel bringen; große helle und dunkle Stellen der Vorlage dämpfen."""
    l = f @ np.array([0.3, 0.5, 0.2], np.float32)
    f = f / (weich(l, glatt) / l.mean())[..., None] ** 0.8
    m = f.mean((0, 1))
    eigen = f / m
    grau = (eigen @ np.array([0.3, 0.5, 0.2], np.float32))[..., None]
    return np.clip((erhalten * eigen + (1 - erhalten) * grau) * np.array(ziel, np.float32), 0.004, 0.9)


def stufe(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mischen(a, b, w, scharf=0.18):
    """Höhen-Mischung: an der Grenze gewinnt, was höher liegt. So greifen die Schichten in Zungen und Brocken ineinander."""
    ha, hb = a[1] + (1 - w) * 2.6, b[1] + w * 2.6
    m = np.maximum(ha, hb) - scharf * 2.6
    wa, wb = np.maximum(ha - m, 0), np.maximum(hb - m, 0)
    s = wa + wb
    t = (wb / s)[..., None]
    return a[0] * (1 - t) + b[0] * t, a[1] * (1 - t[..., 0]) + b[1] * t[..., 0], a[2] * (1 - t[..., 0]) + b[2] * t[..., 0], a[3] * (1 - t[..., 0]) + b[3] * t[..., 0]


def lage(name, kachel, ziel, hoch, **k):
    f, h, r = scan(name, kachel, **k)
    h = np.clip(h, -3.0, 3.0)
    return ton(f, ziel), h, r, h * hoch   # vierter Wert: Höhe in cm


y = (np.arange(H, dtype=np.float32) + 0.5)[:, None] / PX * np.ones((1, W), np.float32)      # cm unter der Oberfläche
grob, mittel, fein = rauschen(1, 5.0, (1.0, 1.0)), rauschen(2, 1.6), rauschen(3, 0.45)
ab = y + 0.9 * grob + 0.8 * mittel + 0.35 * fein                                             # verzogene Tiefe: Schichten tauchen ab und auf

streu = lage("forest_leaves_04", 64 / 3, (0.078, 0.052, 0.032), 0.050, dy=3.0)
humus = lage("brown_mud_rocks_01", 32, (0.090, 0.064, 0.043), 0.085, dx=5.0)
humus2 = lage("rocks_ground_08", 32, (0.104, 0.074, 0.050), 0.085, dx=11.0, dy=7.0, spiegel=True)
unter = lage("rocks_ground_08", 64, (0.118, 0.075, 0.044), 0.16, dx=9.0, dy=4.0)
unter2 = lage("brown_mud_dry", 32, (0.128, 0.081, 0.047), 0.10, dx=3.0, dy=13.0)
unter3 = lage("rocks_ground_08", 32, (0.098, 0.062, 0.037), 0.10, dx=21.0, dy=19.0)
kies = lage("rocks_ground_03", 64, (0.150, 0.108, 0.069), 0.15, dx=30.0, dy=9.0)
grund = lage("rocks_ground_08", 64 / 1, (0.140, 0.102, 0.066), 0.15, dx=40.0, dy=33.0, spiegel=True)



def fleck(x, t, rx, rt):
    """1 an der Stelle (cm von links, cm unter der Oberfläche), läuft unregelmäßig aus. Für Stücke, die man sofort wiedererkennt."""
    dx = (np.arange(W, dtype=np.float32) / PX - x + BREIT / 2) % BREIT - BREIT / 2
    return stufe(1.45, 0.75, np.sqrt((dx[None, :] / rx) ** 2 + ((y - t) / rt) ** 2) + 0.12 * mittel)


hum = mischen(humus, humus2, stufe(-0.4, 0.4, rauschen(11, 2.2)))
b1 = mischen(unter, unter2, stufe(-0.1, 0.9, rauschen(12, 2.6)))
b1 = mischen(b1, unter3, stufe(0.3, 1.1, rauschen(13, 3.0, (0.6, 1.4))))
# Heller Block mit orangem Kiesel und Grasbüschel: auf zwei Seiten zugleich im Bild, darum ersetzt
b1 = mischen(b1, unter2, fleck(56.3, 14.2, 3.2, 3.4))
c1 = mischen(kies, grund, stufe(-0.2, 0.7, rauschen(14, 3.2, (0.6, 1.5))))
c1 = mischen(c1, unter2, np.maximum(fleck(56.3, 14.2, 3.2, 3.4), fleck(27.2, 23.6, 2.8, 2.2)))
p = mischen(streu, hum, stufe(0.15, 0.9, ab))
# Humus reicht in Zungen und an alten Wurzelgängen tiefer
gang = np.maximum(0, rauschen(21, 0.55, (4.5, 1.0)) - 1.1) * 2.6
# Mal ist er nur 1 cm dick, mal reicht er 7 cm tief
p = mischen(p, b1, stufe(1.8, 5.6, ab + 1.7 * rauschen(23, 6.5) - 1.5 * gang * np.exp(-y / 9.0)))
# Dritter Horizont: ab 11 bis 16 cm heller, gelblicher, steiniger Rohboden, die Grenze läuft in Wellen und Taschen
c1 = (c1[0] * np.array([1.34, 1.24, 1.06], np.float32),) + tuple(c1[1:])
p = mischen(p, c1, stufe(11.0, 15.5, ab + 1.8 * grob + 1.2 * rauschen(22, 1.1)))
f, _, r, h = p

# Große Form: Schollen und Spatenspuren aus dem Scan einer ausgegrabenen Erdwand, dazu eigene Ausbrüche
_, wand, _ = scan("excavated_soil_wall", 64, dx=17.0)
_, wand2, _ = scan("excavated_soil_wall", 32, dx=5.0, dy=11.0, spiegel=True)
h = h + 0.15 * wand * stufe(0.5, 4.0, y) + 0.05 * wand2
bruch = stufe(0.7, 2.0, rauschen(33, 1.0, (1.0, 0.8)) + 0.35 * rauschen(34, 0.18) + 0.12 * rauschen(35, 0.06))
h = h - 0.34 * bruch * stufe(0.8, 3.0, y)                                                     # ausgebrochene Brocken
h = h + 0.30 * stufe(1.6, 0.0, y) - 0.22 * np.exp(-((y - 2.6 - 0.5 * grob) / 1.1) ** 2)      # Wurzelfilz steht vor, darunter ausgewaschen

# Feuchte, Rostflecken und graue Bleichzonen, langsam über die Tiefe
nass = 1.0 - 0.30 * stufe(0.2, 1.6, rauschen(41, 4.0, (0.45, 1.6))) - 0.16 * stufe(24.0, 44.0, y)
rost = stufe(0.7, 2.0, rauschen(42, 1.3)) * stufe(9.0, 18.0, y)
bleich = stufe(0.6, 1.8, rauschen(43, 1.7, (2.0, 0.8))) * stufe(12.0, 22.0, y)
f = f * nass[..., None]
f = f * (1 - rost[..., None] * np.array([-0.10, 0.10, 0.32], np.float32)) * (1 + bleich[..., None] * np.array([0.02, 0.12, 0.26], np.float32))

# Fugenschatten aus der Höhe, mehrere Weiten
ao = np.ones_like(h)
for cm, s in ((0.06, 4.0), (0.2, 2.2), (0.7, 1.1), (2.0, 0.5)):
    ao *= np.clip(1.0 - s * np.maximum(weich(h, cm) - h, 0) / (cm ** 0.35), 0.25, 1.0)
ao = np.clip(ao, 0.22, 1.0)
f = f * (0.55 + 0.45 * ao)[..., None]

gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * PX
gy = np.gradient(h, axis=0) * PX
n = np.stack([-gx, gy, np.ones_like(h)], -1)                                                  # OpenGL: +y im Bild nach oben
n /= np.linalg.norm(n, axis=-1, keepdims=True)
print("Höhe cm", h.min(), h.max(), "Std", h.std(), "Farbe", f.mean((0, 1)))
h01 = np.clip((h - np.percentile(h, 0.02)) / HUB, 0, 1)
print("H-Karte bis", h01.max(), "Mittel", h01.mean())


def schreib(a, name, q):
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(name, quality=q, subsampling=0)


ziel = os.path.join(UE, "Rohdaten", "Texturen") if PX == 64 else os.path.join(HIER, "out")
schreib(f ** (1 / 2.2), os.path.join(ziel, "Erdwand_Farbe.jpg"), 92)
schreib(n * 0.5 + 0.5, os.path.join(ziel, "Erdwand_Normal.jpg"), 93)
schreib(np.stack([ao, np.clip(0.55 + 0.45 * r, 0, 1), h01], -1), os.path.join(ziel, "Erdwand_ARH.jpg"), 92)
if PX == 64:
    klein = np.asarray(Image.fromarray(h01).resize((BREIT * 10, TIEF * 10), Image.BOX))
    k = (klein * 255 + 0.5).astype(int)
    with open(os.path.join(UE, "Source", "AntsEverywhere", "Private", "Deko", "ErdwandHoehe.inc"), "w") as o:
        o.write("// Aus Tools/Deko/erdwand_backen.py: Höhe der Erdwand in 1/255 von %.2f cm, %d x %d Werte je 1 mm, Zeile 0 = Oberfläche\n" % (HUB, BREIT * 10, TIEF * 10))
        for z in k:
            o.write(",".join(map(str, z)) + ",\n")
    # Farbe des Fotos je 5 mm für die Krümel und Brocken, die auf der Wand liegen (Erdwand.cpp, Ton)
    ton = np.stack([np.asarray(Image.fromarray(np.clip(f[..., c], 0, 1).astype(np.float32)).resize((BREIT * 2, TIEF * 2), Image.BOX)) for c in range(3)], -1)
    with open(os.path.join(UE, "Source", "AntsEverywhere", "Private", "Deko", "ErdwandTon.inc"), "w") as o:
        o.write("// Aus Tools/Deko/erdwand_backen.py: Farbe der Erdwand (rot, grün, blau; Wurzel der Helligkeit mal 127), %d x %d Werte je 5 mm\n" % (BREIT * 2, TIEF * 2))
        for z in (np.sqrt(ton) * 127 + 0.5).astype(int):
            o.write(",".join(map(str, z.ravel())) + ",\n")
