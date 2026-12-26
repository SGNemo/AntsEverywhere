# -*- coding: utf-8 -*-
"""Zimmer im Hintergrund des Terrariums: Foto (Poly Haven, CC0) laden, drehen, unscharf rechnen, Helligkeit angleichen.

  python zimmer_backen.py [Zwischenordner] [natur|wald]     (braucht das Paket bpy zum Lesen und Schreiben von .hdr)

Ein Foto aus 45 cm Abstand mit 50 mm bei Blende 4 zeichnet ein fernes Zimmer als Scheibchen von 1,6 Grad. Das steckt
hier fest im Bild: kostet im Spiel nichts und gilt auch für die Spiegelung in den Scheiben, denn die liegt genauso weit weg."""
import os
import sys
import urllib.request

import bpy
import numpy as np

WALD = "wald" in sys.argv            # sichtbarer Wald hinter der Landschaft: Stämme, Laub und helle Lücken, wie hinter einer Makroaufnahme
NATUR = WALD or "natur" in sys.argv          # Waldbach für die Umgebung „Natur“ statt des Zimmers, weicher wie bei einer Makroaufnahme
NAME, GRAD, RADIUS, BREITE = ("forest_slope", 275.0, 0.32, 2048) if WALD else ("mossy_forest", 130.0, 1.8, 1024) if NATUR else ("reading_room", 50.0, 0.8, 1024)   # Drehung (Blick von vorn = 3/4 der Bildbreite), Unschärfe in Grad
MITTEL = 0.72   # mittlere Leuchtdichte wie beim früheren Foto: Die Einstellungen des Himmelslichts passen weiter
HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.normpath(os.path.join(HERE, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Texturen"))
URL = "https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/%s_2k.hdr"


def laden(p):
    im = bpy.data.images.load(os.path.abspath(p))
    w, h = im.size
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    return a.reshape(h, w, 4)[:, :, :3]    # Zeile 0 = unten


def mittel(a):
    h = a.shape[0]
    g = np.cos((np.arange(h) + 0.5) / h * np.pi - np.pi / 2)
    return float(((a @ [0.2126, 0.7152, 0.0722]).mean(1) * g).sum() / g.sum())


def lampe_an(a):
    """Die Stehlampe im Foto ist aus. Abends brennt sie: Schirm leuchtet warm, ein weicher Schein liegt auf der Wand."""
    H, W = a.shape[:2]
    y, x = np.mgrid[0:H, 0:W]
    u, v = (x + 0.5) / W, 1.0 - (y + 0.5) / H          # v von oben
    oben, unten, mitte = 0.409, 0.487, 0.845
    t = np.clip((v - oben) / (unten - oben), 0, 1)
    rand = 0.019 + 0.017 * t                            # Schirm wird nach unten breiter
    weich = lambda e: np.clip(e * 400 + 0.5, 0, 1)
    schirm = weich(rand - abs(u - mitte)) * weich(v - oben) * weich(unten - v)
    wa = np.exp(-(((u - mitte) * 2) ** 2 + (v - 0.44) ** 2) / 0.012)
    warm = np.array([1.0, 0.62, 0.30])
    hell = 5.0 + 5.0 * np.exp(-((t - 0.55) / 0.35) ** 2)   # Birne etwa in der Mitte
    return a * (1 + (schirm * hell)[..., None] * warm + (0.9 * wa * (1 - schirm))[..., None] * warm)


def main():
    rest = [x for x in sys.argv[1:] if x not in ("natur", "wald")]
    tmp = rest[0] if rest else HERE
    p = os.path.join(tmp, NAME + "_2k.hdr")
    if not os.path.exists(p):
        r = urllib.request.Request(URL % NAME, headers={"User-Agent": "asset-fetch/1.0"})
        open(p, "wb").write(urllib.request.urlopen(r, timeout=180).read())
    a = np.minimum(laden(p), 40.0) if NATUR else lampe_an(laden(p))
    H, W = a.shape[:2]
    h, w = BREITE // 2, BREITE
    la = (np.arange(h) + 0.5) / h * np.pi - np.pi / 2
    lo = (np.arange(w) + 0.5) / w * 2 * np.pi
    lo, la = np.meshgrid(lo, la)
    if WALD:                 # die Kamera schaut leicht nach unten: Stämme und helle Lücken 14 Grad tiefer, sonst sieht man nur Waldboden
        la = la + np.radians(14.0) * np.cos(la)
    d = np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)], -1)
    t1 = np.stack([-np.sin(lo), np.cos(lo), 0 * lo], -1)
    t2 = np.cross(d, t1)
    out = np.zeros((h, w, 3))
    n = 96
    for k in range(n):       # Kreisscheibe, gleichmäßig belegt (Sonnenblume)
        r, f = np.sqrt((k + 0.5) / n) * np.radians(RADIUS), k * 2.39996323
        q = d + r * (np.cos(f) * t1 + np.sin(f) * t2)
        q /= np.linalg.norm(q, axis=-1, keepdims=True)
        u = (np.arctan2(q[..., 1], q[..., 0]) / (2 * np.pi) + GRAD / 360.0) % 1.0 * W - 0.5
        v = np.clip((np.arcsin(np.clip(q[..., 2], -1, 1)) / np.pi + 0.5) * H - 0.5, 0, H - 1.001)
        u0, v0 = np.floor(u).astype(int), np.floor(v).astype(int)
        fu, fv = (u - u0)[..., None], (v - v0)[..., None]
        for dv, gv in ((0, 1 - fv), (1, fv)):
            for du, gu in ((0, 1 - fu), (1, fu)):
                out += a[v0 + dv, (u0 + du) % W] * gv * gu
    out /= n
    if WALD:                 # im Bild zählt der Streifen um den Horizont: sein mittlerer Ton wird 0,18 (mittleres Grau)
        hell = (out @ [0.2126, 0.7152, 0.0722])[..., None]
        farbe = np.clip(1.0 + (out / (hell + 1e-4) - 1.0) * 1.35, 0.3, 2.2)
        # mittlerer Ton je Himmelsrichtung, über rund 60 Grad geglättet: in jeder Richtung ähnlich hell
        spalte = np.fft.rfft(np.log(hell[int(h * 0.42):int(h * 0.55), :, 0] + 1e-4).mean(0))
        spalte *= np.exp(-0.5 * (np.arange(len(spalte)) / 2.5) ** 2)
        grau = np.exp(np.fft.irfft(spalte, w))[None, :, None]
        # kräftigere Kontraste als im Foto: dunkle Stämme und Dickicht, helle Lücken (Runde 22: blasse, leere Fläche)
        ton = (hell / grau) ** 1.7
        out = farbe * 0.15 * ton / (1.0 + ton / 14.0)     # Lichter laufen weich aus
    else:
        out *= MITTEL / mittel(out)
    im = bpy.data.images.new("zimmer", w, h, float_buffer=True)
    im.pixels.foreach_set(np.concatenate([out, np.ones((h, w, 1))], -1).astype(np.float32).ravel())
    im.filepath_raw = os.path.join(TEX, "wald_2k.hdr" if WALD else "natur_1k.hdr" if NATUR else "zimmer_1k.hdr")
    im.file_format = "HDR"
    im.save()
    print("Zimmer", im.filepath_raw, "mittlere Leuchtdichte", round(mittel(out), 3))


if __name__ == "__main__":
    main()
