#!/usr/bin/env python3
"""Mischt eine Hörprobe aus der Ausgabe von `tonlab probe`:  mischen.py ton.txt aus.wav [--ohne-musik]"""
import os
import sys

import numpy as np
import soundfile as sf

SR = 48000
TON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Ton")
LOOPS = ["Krabbeln", "Gewimmel", "Zimmer", "Tag", "Nacht", "Wiese", "Fliege", "Kaefer", "Koenigin"]  # wie AntTon::Loop
MUSIK = 0.55  # wie AntTon::MusicGain


def laden(name):
    p = os.path.join(TON, name)
    x = sf.read(p + (".wav" if os.path.exists(p + ".wav") else ".ogg"), always_2d=True)[0]
    return np.repeat(x, 2, 1) if x.shape[1] == 1 else x


zeilen = [z.split() for z in open(sys.argv[1]) if z[0] in "BKM"]
bilder = np.array([[float(v) for v in z[1:]] for z in zeilen if z[0] == "B"])
n = int((bilder[-1, 0] + 2) * SR)
out = np.zeros((n, 2))
t = np.arange(n) / SR
for k, name in enumerate(LOOPS):
    if bilder[:, k + 1].max() > 0:
        x = laden("S_Schleife_" + name)
        out += x[np.arange(n) % len(x)] * np.interp(t, bilder[:, 0], bilder[:, k + 1])[:, None]
for z in zeilen:
    if z[0] == "K":
        at, name, gain, pitch, pan = float(z[1]), z[2], float(z[3]), float(z[4]), float(z[5])
        x = laden(name)
        g = np.arange(0, len(x) - 1, pitch)
        x = np.stack([np.interp(g, np.arange(len(x)), x[:, c]) for c in range(2)], 1)
        a = (pan + 1) * np.pi / 4
        x = x * gain * np.array([np.cos(a), np.sin(a)]) * 1.41
    elif z[0] == "M" and "--ohne-musik" not in sys.argv:
        at, x = float(z[1]), laden(z[2]) * MUSIK
    else:
        continue
    i = int(at * SR)
    m = min(len(x), n - i)
    out[i:i + m] += x[:m]
f = SR * 2
out[-f:] *= np.linspace(1, 0, f)[:, None]
print("Spitze %.2f" % np.abs(out).max())
sf.write(sys.argv[2], np.clip(out, -1, 1), SR)
