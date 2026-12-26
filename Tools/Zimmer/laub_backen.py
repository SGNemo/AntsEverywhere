"""Schattenbild des Laubdachs für die Sonne in der Umgebung „Natur“ (M_Blaetterlicht in ae_aufbau.py).

Aufruf: python3 Tools/Zimmer/laub_backen.py        (braucht numpy und Pillow, rund 10 Sekunden)
Schreibt Rohdaten/Texturen/Laubschatten.png, nahtlos kachelbar. Rot = Zweig dicht über dem Boden (klare Blattumrisse,
Kachel 44 cm), Grün = Laub weiter oben (größere, weichere Flecken, Kachel 66 cm). Weiß = Sonne kommt durch.
Alles gerechnet, kein fremdes Bild.
"""
import os
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ZIEL = os.path.join(HERE, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Texturen", "Laubschatten.png")
N = 1024


def vieleck(d, p):
    """Zeichnet auch über den Rand hinaus auf der Gegenseite weiter: nahtlos."""
    for dx in (-N, 0, N):
        for dy in (-N, 0, N):
            q = p + (dx, dy)
            if q[:, 0].max() > 0 and q[:, 0].min() < N and q[:, 1].max() > 0 and q[:, 1].min() < N:
                d.polygon([tuple(x) for x in q], fill=255)


def blatt(rng, ort, winkel, lang):
    """Buchenblatt: eiförmig mit Spitze, leicht gewellt und je nach Neigung zur Sonne verschieden schmal."""
    t = np.linspace(0, 1, 24)
    b = np.sin(np.pi * t ** 0.85) ** 0.9 * lang * rng.uniform(0.14, 0.34)
    b *= 1 + 0.05 * np.sin(t * 40 + rng.uniform(0, 6))
    bogen = rng.uniform(-0.12, 0.12) * lang * np.sin(np.pi * t)
    x = np.concatenate([t, t[::-1]]) * lang
    y = np.concatenate([bogen + b, (bogen - b)[::-1]])
    c, s = np.cos(winkel), np.sin(winkel)
    return np.stack([ort[0] + c * x - s * y, ort[1] + s * x + c * y], -1)


def zweig(d, rng, ort, winkel, lang, blattlang, dick):
    """Zweig mit wechselständigen Blättern, leicht gebogen."""
    n = max(4, int(lang / (blattlang * 0.42)))
    p, w = np.array(ort, float), winkel
    for i in range(n):
        q = p + lang / n * np.array([np.cos(w), np.sin(w)])
        r = dick * (1 - 0.7 * i / n) * np.array([-np.sin(w), np.cos(w)])
        vieleck(d, np.array([p + r, q + r, q - r, p - r]))
        seite = 1 if i % 2 else -1
        if rng.random() < 0.88:
            vieleck(d, blatt(rng, q, w + seite * rng.uniform(0.6, 1.1), blattlang * rng.uniform(0.65, 1.1)))
        p, w = q, w + rng.uniform(-0.16, 0.16)
    vieleck(d, blatt(rng, p, w, blattlang))


def ast(d, rng, ort, winkel, lang, blattlang, dick):
    """Ast mit Seitenzweigen: Blätter stehen in dichten Büscheln, dazwischen bleibt freie Sonne."""
    p, w, n = np.array(ort, float), winkel, 7
    for i in range(n):
        q = p + lang / n * np.array([np.cos(w), np.sin(w)])
        r = dick * (1.2 - i / n) * np.array([-np.sin(w), np.cos(w)])
        vieleck(d, np.array([p + r, q + r, q - r, p - r]))
        zweig(d, rng, q, w + (1 if i % 2 else -1) * rng.uniform(0.5, 1.0), lang * rng.uniform(0.18, 0.5) * (1.1 - 0.6 * i / n), blattlang, dick * 0.45)
        p, w = q, w + rng.uniform(-0.22, 0.22)


def lage(seed, aeste, lang, blattlang, dick, unscharf):
    rng = np.random.default_rng(seed)
    im = Image.new("L", (N, N), 0)
    d = ImageDraw.Draw(im)
    haupt = rng.uniform(0, 2 * np.pi)          # Äste eines Baums zeigen grob in dieselbe Richtung
    for _ in range(aeste):
        ast(d, rng, rng.uniform(0, N, 2), haupt + rng.normal(0, 0.6), lang * rng.uniform(0.7, 1.2), blattlang, dick)
    a = 1.0 - np.asarray(im, float) / 255
    # Die Sonne ist eine Scheibe: der Rand des Schattens ist der Schnitt mit einem Kreis, kein Gauß
    f = np.fft.fftfreq(N) * N
    x, y = np.meshgrid(f, f)
    k = np.clip(unscharf + 0.5 - np.hypot(x, y), 0, 1)
    a = np.fft.ifft2(np.fft.fft2(a) * np.fft.fft2(k / k.sum())).real
    print("Anteil Sonne", round(a.mean(), 2))
    return np.clip(a, 0, 1)


if __name__ == "__main__":
    nah = lage(5, 5, 620, 62, 4.0, 4.0)          # Blätter rund 3 cm, Rand 0,3 cm weich
    fern = lage(12, 5, 760, 78, 8.0, 7.0)        # Blätter rund 5 cm, Rand 1 cm weich
    b = np.stack([nah, fern, np.ones((N, N))], -1)
    Image.fromarray((b * 255 + 0.5).astype("uint8")).save(ZIEL, optimize=True)
    print(os.path.normpath(ZIEL), os.path.getsize(ZIEL) // 1024, "KB")
