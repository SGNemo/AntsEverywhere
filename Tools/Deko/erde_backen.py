"""Macht aus zwei Foto-Scans die Erde des Terrariums (M_Sand): Rohdaten/Texturen/SandDetail_* (Krümel, Fasern) und
ErdeFein_* (Körnchen für die Nahsicht). Große helle und dunkle Stellen werden herausgerechnet: Sie wiederholten sich mit
jeder Kachel und waren von weitem als Muster zu sehen; Flecken macht das Material.
Vorher quellen_laden.py. Aufruf: python3 erde_backen.py"""
import os

import numpy as np
from PIL import Image

HIER = os.path.dirname(os.path.abspath(__file__))
ZIEL = os.path.join(HIER, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Texturen")
LUM = np.array([0.3, 0.5, 0.2], np.float32)


def weich(a, sigma):
    """Gauß über die Kachelgrenze hinweg, sigma als Anteil der Kachel."""
    f = [np.fft.fftfreq(n) * n for n in a.shape]
    g = np.exp(-2 * (np.pi * sigma) ** 2 * (f[0][:, None] ** 2 + f[1][None, :] ** 2))
    return np.fft.ifft2(np.fft.fft2(a) * g).real.astype(np.float32)


def ohne_furchen(*bilder, nah=1.5):
    """Nimmt Furchen heraus, ohne die Krümel anzutasten: Das Ackerfoto hat gerade senkrechte und waagrechte Rillen, die im
    Terrarium von weitem wie Gewebe aussahen. Für jede Größe von Einzelheiten wird jede Richtung, die stärker ist als der
    Durchschnitt aller Richtungen, auf diesen gesenkt. Mehrere Bilder (Hang nach rechts und nach oben) gemeinsam."""
    F = [np.fft.fft2(b) for b in bilder]
    kraft = sum(np.abs(f) ** 2 for f in F)
    n = kraft.shape[0]
    k = np.fft.fftfreq(n) * n
    ring = np.hypot(k[:, None], k[None, :])
    stufe = np.where(ring < 1, 0, np.log2(np.maximum(ring, 1)) * 4 + 1).astype(int)
    mittel = (np.bincount(stufe.ravel(), kraft.ravel()) / np.maximum(np.bincount(stufe.ravel()), 1))[stufe]
    zeit = np.exp(-2 * (np.pi * nah / n) ** 2 * ring ** 2)      # Gauß im Frequenzbild, nah in Schritten
    hier = np.maximum(np.fft.ifft2(np.fft.fft2(kraft) * zeit).real, 1e-9)
    g = np.minimum(1, np.sqrt(mittel / hier))
    r = [np.fft.ifft2(f * g).real.astype(np.float32) for f in F]
    return r if len(r) > 1 else r[0]


def ohne_rille(a, senkrecht):
    """Einzelne lange gerade Rillen: wo der Mittelwert entlang der Rille deutlich heraussticht, wird er abgezogen."""
    n = a.shape[0]
    f = np.fft.fftfreq(n) * n
    for schmal in (0.0025, 0.006):
        for _ in range(2):
            y, x = (0.03, schmal) if senkrecht else (schmal, 0.03)
            g = np.exp(-2 * np.pi ** 2 * ((y * f[:, None]) ** 2 + (x * f[None, :]) ** 2))
            l = np.fft.ifft2(np.fft.fft2(a) * g).real
            a = a - (np.sign(l) * np.maximum(np.abs(l) - 1.0 * l.std(), 0)).astype(np.float32)
    return a


def lies(asset, teil, size):
    d = os.path.join(HIER, "quellen", asset, "textures")
    f = next(x for x in sorted(os.listdir(d)) if teil in x)
    return np.asarray(Image.open(os.path.join(d, f)).convert("RGB").resize((size, size), Image.LANCZOS), np.float32) / 255.0


def schreib(a, name, q):
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(ZIEL, name), quality=q, subsampling=0)


def farbe(a, sigma, staerke, hell):
    """Linear, Mittel 0,25 in allen drei Kanälen: nur Struktur und Farbunterschiede, die Grundfarbe gibt das Material."""
    a = a ** 2.2
    lum = a @ LUM
    grob = weich(lum, sigma)
    a = a / a.mean((0, 1)) * (lum.mean() / grob)[..., None] ** staerke
    l = np.log(np.maximum(a @ LUM, 1e-3))
    a = a * np.exp(ohne_furchen(l - l.mean()) - (l - l.mean()))[..., None]
    # Strohhelle Fasern dämpfen und bräunen: einzelne helle Büschel verraten sonst die Kachel
    l = np.maximum(a @ LUM / (a @ LUM).mean(), 1e-3)
    h = np.clip((l - hell) / hell, 0, 1)[..., None]
    a = a * (np.minimum(l, hell + 0.25 * (l - hell)) / l)[..., None] * (1 - h * np.array([0.0, 0.18, 0.40], np.float32))
    a = a / a.mean((0, 1))
    a[..., 2] = np.minimum(a[..., 2], 1.12 * (a[..., 0] + a[..., 1]) / 2)     # bläuliche Splitter gibt es in Terrarienerde nicht
    return (a / a.mean((0, 1)) * 0.25).clip(0, 1) ** (1 / 2.2)


def eben(n, sigma):
    """Normalen-Karte ohne große Dellen (Furchen, Schuhabdrücke): sie passen nicht zur Form im Terrarium."""
    v = n * 2 - 1
    s = v[..., :2] / np.maximum(v[..., 2:], 0.15)
    for c in (0, 1):
        s[..., c] -= weich(s[..., c], sigma)
    s[..., 0], s[..., 1] = ohne_furchen(s[..., 0], s[..., 1])
    s[..., 0], s[..., 1] = ohne_rille(s[..., 0], True), ohne_rille(s[..., 1], False)
    v = np.concatenate((s, np.ones_like(s[..., :1])), -1)
    return v / np.linalg.norm(v, axis=-1, keepdims=True) * 0.5 + 0.5


def flicken(a, x, y, dx, dy, r=46):
    """Auffällige Einzelstücke (weiße Steinchen mit schwarzem Kern sahen aus wie Augen) mit Erde von nebenan überdecken."""
    n = 2 * r
    v, u = np.mgrid[-r:r, -r:r]
    m = np.clip((r - np.hypot(u, v)) / 14, 0, 1)[..., None]
    q = a[y + dy - r:y + dy - r + n, x + dx - r:x + dx - r + n].copy()
    a[y - r:y - r + n, x - r:x - r + n] = a[y - r:y - r + n, x - r:x - r + n] * (1 - m) + q * m


erde = lies("farm_soil", "_diff_", 4096)
flicken(erde, 128, 2009, 0, 100)
flicken(erde, 985, 2943, 0, 100)
schreib(farbe(erde, 0.012, 0.95, 1.5), "SandDetail_Albedo.jpg", 86)
schreib(eben(lies("farm_soil", "_nor_gl_", 4096), 0.03), "SandDetail_Normal.jpg", 86)
b = lies("farm_soil", "_arm_", 2048)
for c in (0, 1):
    b[..., c] = np.clip(ohne_furchen(b[..., c] - weich(b[..., c], 0.03)) + b[..., c].mean(), 0, 1)
b[..., 2] = 0
schreib(b, "SandDetail_ARM.jpg", 88)
schreib(farbe(lies("brown_mud_03", "_diff_", 2048), 0.02, 0.9, 2.2), "ErdeFein_Albedo.jpg", 88)
schreib(eben(lies("brown_mud_03", "_nor_gl_", 2048), 0.02), "ErdeFein_Normal.jpg", 88)
