# -*- coding: utf-8 -*-
"""Entwickelt die linearen Filmbilder: Lichthof, Blendenstern-Schein, Randabfall, Farbsäume, Tonwerte (AgX), Farbstimmung, Korn, Kinostreifen, Untertitel.
  python3 entwickeln.py ORDNER ZIEL.mp4|ZIELORDNER [Belichtung] [--text kino.json]"""
import glob
import os
import subprocess
import sys

import cv2
import numpy as np


def lesen(p):
    import OpenEXR
    with OpenEXR.File(p) as f:
        k = f.channels()
        return (k["RGB"].pixels if "RGB" in k else np.stack([k[c].pixels for c in "RGB"], -1)).astype(np.float32)


M1 = np.array([[.842479062253094, .0784335999999992, .0792237451477643], [.0423282422610123, .878468636469772, .0791661274605434], [.0423756549057051, .0784336, .879142973793104]], np.float32)
M2 = np.array([[1.19687900512017, -.0980208811401368, -.0990297440797205], [-.0528968517574562, 1.15190312990417, -.0989611768448433], [-.0529716355144438, -.0980434501171241, 1.15107367264116]], np.float32)


def agx(x, kontrast=1.0, satt=1.0):
    x = np.clip(np.log2(np.maximum(x @ M1.T, 1e-10)), -12.47393, 4.026069)
    x = (x + 12.47393) / (4.026069 + 12.47393)
    a, b = x * x, x ** 4
    x = 15.5 * b * a - 40.14 * b * x + 31.96 * b - 6.868 * a * x + .4298 * a + .1191 * x - .00232
    x = np.clip(x, 0, 1) ** kontrast
    l = (x @ np.array([.2126, .7152, .0722], np.float32))[..., None]
    x = l + satt * (x - l)
    return np.clip(x @ M2.T, 0, 1)


def bild(L, nr, bel=1.0, licht=1.0, korn=1.0):
    h, w = L.shape[:2]; s = w / 1280
    L = np.minimum(L * bel, 60)
    # Schein um helle Stellen: mehrere Weiten, warm (Lichthof des Films) nah, neutral weit
    hell = np.maximum(L - 1.1, 0)
    schein = 0
    for r, g in ((3, .10), (11, .065), (38, .040), (110, .026)):
        k = cv2.GaussianBlur(hell, (0, 0), r * s)
        schein = schein + k * g * licht * np.array([1.12, .98, .86] if r < 20 else [1, 1, 1], np.float32)
    L = L + schein + cv2.GaussianBlur(L, (0, 0), 60 * s) * .035 * licht
    # Farbsäume und Schärfeabfall nach außen
    y, x = np.mgrid[0:h, 0:w].astype(np.float32); cx, cy = (x - w / 2) / (w / 2), (y - h / 2) / (w / 2); r2 = cx * cx + cy * cy
    K = [cv2.remap(L[..., c], (cx * (1 + f * r2)) * w / 2 + w / 2, (cy * (1 + f * r2)) * w / 2 + h / 2, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REFLECT) for c, f in ((0, -.0010), (1, 0), (2, .0012))]
    L = np.maximum(np.stack(K, -1), 0)
    L = L * (1 / (1 + .42 * r2) ** 2)[..., None]
    D = agx(L, 1.22, 1.14)
    # Farbstimmung: Schatten kühl-grün, Lichter warm
    l = (D @ np.array([.2126, .7152, .0722], np.float32))[..., None]
    D = D + (1 - l) ** 2 * np.array([-.016, .000, .014], np.float32) + l ** 1.5 * np.array([.020, .004, -.018], np.float32)
    # leicht nachschärfen, dann Korn
    D = D + .35 * (D - cv2.GaussianBlur(D, (0, 0), .9 * s))
    g = np.random.default_rng(nr)
    k = cv2.GaussianBlur(g.normal(0, 1, (h, w)).astype(np.float32), (0, 0), .62 * s); k /= k.std()
    kf = cv2.GaussianBlur(g.normal(0, 1, (h, w, 3)).astype(np.float32), (0, 0), .8 * s); kf /= kf.std()
    D = D + korn * (k[..., None] * .0065 + kf * .002) * (1.25 - .8 * l)
    return (np.clip(D, 0, 1) * 255 + .5).astype(np.uint8)


if __name__ == "__main__":
    a = sys.argv[1:]
    F = sorted(glob.glob(os.path.join(a[0], "b_*.exr"))) if os.path.isdir(a[0]) else [a[0]]
    bel = float(a[2]) if len(a) > 2 else 1.0
    os.makedirs(a[1], exist_ok=True)
    for p in F:
        n = int(os.path.basename(p)[2:-4])
        cv2.imwrite(os.path.join(a[1], "b_%05d.jpg" % n), bild(lesen(p), n, bel)[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 95])
