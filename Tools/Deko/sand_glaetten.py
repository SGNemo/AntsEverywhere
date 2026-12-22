"""Nimmt den Erd-Fotos (SandDetail_*) die großflächigen hellen und dunklen Stellen: Sie wiederholen sich mit jeder 3,5-cm-Kachel
und waren von weitem als Muster zu sehen. Körner und Mittelwert bleiben; große Flecken macht das Material (M_Sand).
Aufruf: python3 sand_glaetten.py QUELLORDNER   (Originale; schreibt nach Rohdaten/Texturen)"""
import os
import sys

import numpy as np
from PIL import Image

ZIEL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Texturen")


def weich(a, sigma):
    """Gauß über die Kachelgrenze hinweg, sigma als Anteil der Kachel."""
    f = [np.fft.fftfreq(n) * n for n in a.shape]
    g = np.exp(-2 * (np.pi * sigma) ** 2 * (f[0][:, None] ** 2 + f[1][None, :] ** 2))
    return np.fft.ifft2(np.fft.fft2(a) * g).real


def lies(name):
    return np.asarray(Image.open(os.path.join(sys.argv[1], name)).convert("RGB"), np.float32) / 255.0


a = lies("SandDetail_Albedo.jpg") ** 2.2
for c in range(3):
    m = a[..., c].mean()
    # Mittelwert und örtliche Streuung angleichen: einzelne Kiesnester fallen sonst weiter auf
    a[..., c] = a[..., c] / weich(a[..., c], 0.035) * m
    d = a[..., c] - m
    s = np.sqrt(weich(d * d, 0.05))
    a[..., c] = m + d * np.clip(s.mean() / s, 0.6, 1.6)
Image.fromarray((np.clip(a, 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8)).save(os.path.join(ZIEL, "SandDetail_Albedo.jpg"), quality=92)
b = lies("SandDetail_ARM.jpg")
for c in (0, 1):
    b[..., c] = np.clip(b[..., c] - weich(b[..., c], 0.035) + b[..., c].mean(), 0, 1)
Image.fromarray((b * 255 + 0.5).astype(np.uint8)).save(os.path.join(ZIEL, "SandDetail_ARM.jpg"), quality=92, subsampling=0)
