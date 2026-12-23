#!/usr/bin/env python3
"""Alle Geräusche des Spiels, vollständig gerechnet (keine fremden Aufnahmen, also auch keine fremden Lizenzen).

    python3 Tools/TonLab/klaenge.py [ZIEL]      (Vorgabe: Unreal/AntsEverywhere/Rohdaten/Ton)

Braucht numpy, scipy, soundfile. Fester Zufall: gleicher Aufruf = gleiche Klänge.
Idee: aus der Ferne hört man nur ein ruhiges Zimmer. Nah am Glas klingt es, als läge ein Kontaktmikrofon an der Scheibe:
einzelne Sandkörner, Kiefer an der Erde, sehr viele winzige Schritte.

- Körner und Schritte: kurze Stöße aus gefiltertem Rauschen, zufällig verteilt (wie echter rieselnder Sand).
- Wasser: Luftblasen, jede ein kurzer Ton, dessen Höhe aus der Blasengröße folgt (Minnaert).
- Glas, Schalter, Schlauch: abklingende Eigentöne plus Aufschlag.
- Schleifen sind nahtlos: Rauschen wird im Kreis gerechnet, Ereignisse laufen über das Ende in den Anfang.
"""
import os
import sys

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

SR = 48000
HIER = os.path.dirname(os.path.abspath(__file__))
ZIEL = os.path.join(HIER, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Ton")


# ------------------------------------------------------------------------------------------------ Bausteine

def band(x, lo=None, hi=None, order=2):
    if lo and hi:
        s = butter(order, [lo, hi], "band", fs=SR, output="sos")
    elif lo:
        s = butter(order, lo, "high", fs=SR, output="sos")
    else:
        s = butter(order, hi, "low", fs=SR, output="sos")
    return sosfilt(s, x)


def kreisrauschen(rng, n, form):
    """Rauschen, das nach n Werten nahtlos von vorn beginnt; form(f) = Stärke je Frequenz."""
    f = np.fft.rfftfreq(n, 1 / SR)
    sp = np.exp(2j * np.pi * rng.random(len(f))) * form(np.maximum(f, 1.0))
    sp[0] = 0
    x = np.fft.irfft(sp, n)
    return x / np.sqrt(np.mean(x * x))


def huelle_langsam(rng, n, sekunden, tiefe):
    """Langsames Auf und Ab um 1, ebenfalls nahtlos; tiefe in dB (Standardabweichung)."""
    f = np.fft.rfftfreq(n, 1 / SR)
    sp = np.exp(2j * np.pi * rng.random(len(f))) * np.exp(-(f * sekunden) ** 2)
    sp[0] = 0
    x = np.fft.irfft(sp, n)
    return 10 ** (tiefe * x / np.std(x) / 20)


def dazu(out, x, at, gain=1.0, pan=0.0, kreis=False):
    """Mono-Ereignis x in Stereo out mischen (pan -1..1, gleiche Leistung)."""
    a = (pan + 1) * np.pi / 4
    g = np.array([np.cos(a), np.sin(a)]) * gain
    at = int(at)
    if kreis:
        idx = (at + np.arange(len(x))) % len(out)
        np.add.at(out, idx, x[:, None] * g)
    else:
        n = min(len(x), len(out) - at)
        if n > 0:
            out[at:at + n] += x[:n, None] * g


def abkling(n, tau):
    return np.exp(-np.arange(n) / (tau * SR))


def korn(rng, hell=1.0, laenge=1.0):
    """Ein Sandkorn schlägt auf: 1 bis 4 ms, je kleiner desto heller."""
    n = int(SR * 0.012 * laenge)
    f = np.clip(4200 * hell * np.exp(rng.normal(0, 0.35)), 900, 15000)
    t = np.arange(n) / SR
    tau = rng.uniform(0.0005, 0.0016) * laenge
    x = np.sin(2 * np.pi * f * t + rng.random() * 6.28) * np.exp(-t / tau)
    x += 0.7 * np.sin(2 * np.pi * f * rng.uniform(1.5, 1.9) * t) * np.exp(-t / (tau * 0.6))
    x += 0.5 * rng.normal(0, 1, n) * np.exp(-t / (tau * 0.4))
    x[:6] *= np.linspace(0, 1, 6)  # weicher Einsatz, kein digitales Knacken
    return x


def eigentoene(freqs, taus, gains, sekunden):
    t = np.arange(int(SR * sekunden)) / SR
    return sum(g * np.sin(2 * np.pi * f * t) * np.exp(-t / d) for f, d, g in zip(freqs, taus, gains))


def blase(rng, f, tau=None, steigt=0.1):
    """Luftblase im Wasser: Ton f, der beim Aufsteigen etwas höher wird."""
    tau = tau or 0.13 * (300 / f) ** 0.7 * 0.6
    n = int(SR * min(0.25, tau * 7))
    t = np.arange(n) / SR
    ph = 2 * np.pi * f * (t + steigt * t * t / (2 * tau * 4))
    x = np.sin(ph) * np.exp(-t / tau)
    x[:24] *= np.linspace(0, 1, 24)
    return x


def raum(x, sekunden=0.35, anteil=0.15, dunkel=5000, seed=9):
    """Kleiner Zimmerhall, damit nichts künstlich trocken klingt."""
    rng = np.random.default_rng(seed)
    n = int(SR * sekunden)
    ir = rng.normal(0, 1, (n, 2)) * np.exp(-6.9 * np.arange(n) / n)[:, None]
    ir[: int(0.004 * SR)] = 0
    ir = np.stack([band(ir[:, k], 180, dunkel) for k in range(2)], 1)
    ir /= np.sqrt(np.sum(ir ** 2, 0))
    m = len(x) + n
    nass = np.fft.irfft(np.fft.rfft(x, m, axis=0) * np.fft.rfft(ir, m, axis=0), m, axis=0)
    out = np.zeros((m, 2))
    out[:len(x)] = x
    return out + anteil * nass


def raum_kreis(x, sekunden, anteil, dunkel, seed=11):
    rng = np.random.default_rng(seed)
    n = int(SR * sekunden)
    ir = rng.normal(0, 1, (n, 2)) * np.exp(-6.9 * np.arange(n) / n)[:, None]
    ir = np.stack([band(ir[:, k], 150, dunkel) for k in range(2)], 1)
    ir /= np.sqrt(np.sum(ir ** 2, 0))
    m = len(x)
    return (1 - anteil) * x + anteil * np.fft.irfft(np.fft.rfft(x, axis=0) * np.fft.rfft(ir, m, axis=0), m, axis=0)


def ausklang(x, sekunden=0.03):
    n = min(len(x), int(SR * sekunden))
    x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n))[:, None] if x.ndim == 2 else np.cos(np.linspace(0, np.pi / 2, n))
    return x


# ------------------------------------------------------------------------------------------------ Einzelklänge (nah am Glas)

def korn_faellt(rng):
    """Ameise legt einen Krümel ab: ein Aufprall, ein paar Hüpfer, lose Körner."""
    out = np.zeros((int(SR * 0.35), 2))
    hell = rng.uniform(0.6, 1.0)
    t, dt, g = 0.004, rng.uniform(0.03, 0.055), 1.0
    for _ in range(rng.integers(3, 6)):
        dazu(out, korn(rng, hell, 1.6), t * SR, g, rng.uniform(-0.2, 0.2))
        t += dt
        dt *= rng.uniform(0.5, 0.7)
        g *= rng.uniform(0.35, 0.6)
    for _ in range(rng.integers(4, 12)):
        dazu(out, korn(rng, 1.4), (0.01 + rng.exponential(0.05)) * SR, 0.25 * rng.random() ** 2, rng.uniform(-0.5, 0.5))
    return out


def knabbern(rng):
    """Kiefer lösen einen Krümel: kurzes, unregelmäßiges Schaben, am Ende bricht er heraus."""
    out = np.zeros((int(SR * 0.6), 2))
    t = 0.01
    rate = rng.uniform(55, 95)
    ende = rng.uniform(0.2, 0.38)
    while t < ende:
        s = np.sin(np.pi * t / ende) ** 0.7
        dazu(out, korn(rng, rng.uniform(0.45, 0.8), 1.2), t * SR, 0.35 * s * rng.uniform(0.3, 1.0), rng.uniform(-0.15, 0.15))
        t += rng.uniform(0.6, 1.5) / rate
        if rng.random() < 0.06:
            t += rng.uniform(0.02, 0.05)
    for _ in range(rng.integers(3, 6)):
        dazu(out, korn(rng, 0.45, 2.2), (ende + rng.exponential(0.012)) * SR, rng.uniform(0.5, 1.0), rng.uniform(-0.2, 0.2))
    for _ in range(rng.integers(6, 16)):
        dazu(out, korn(rng, 1.3), (ende + 0.01 + rng.exponential(0.06)) * SR, 0.3 * rng.random() ** 2, rng.uniform(-0.5, 0.5))
    return out


def rieseln(rng):
    """Eine Stelle rutscht nach: Hunderte Körner, erst dicht, dann einzeln."""
    dauer = rng.uniform(0.9, 1.6)
    out = np.zeros((int(SR * (dauer + 0.4)), 2))
    n = rng.integers(260, 480)
    for t in rng.gamma(1.8, dauer / 5.5, n):
        dazu(out, korn(rng, rng.uniform(0.7, 1.5)), (0.01 + t) * SR, 0.8 * rng.random() ** 3 + 0.03, np.clip(rng.normal(0, 0.45), -1, 1))
    k = len(out)
    t = np.arange(k) / SR
    bett = band(rng.normal(0, 1, k), 1800, 8000) * (t / dauer * 5.5) * np.exp(1 - t / dauer * 5.5) * 0.02
    return out + bett[:, None]


# ------------------------------------------------------------------------------------------------ Eingriffe des Halters

def tropfen(rng, f0=None):
    out = np.zeros((int(SR * 0.4), 2))
    f = f0 or rng.uniform(750, 1300)
    dazu(out, korn(rng, 0.8, 1.2), 0.004 * SR, 0.10)
    dazu(out, blase(rng, f, rng.uniform(0.014, 0.024), 0.5), 0.022 * SR, 0.8)
    if rng.random() < 0.6:
        dazu(out, blase(rng, f * rng.uniform(1.5, 2.1), 0.009, 0.4), rng.uniform(0.05, 0.08) * SR, 0.25, 0.1)
    return raum(out, 0.3, 0.2)


def wasser_schale(rng):
    """Wasser läuft in eine kleine Schale: viele Blasen, erst einzelne, dann dicht, tröpfelt aus."""
    d = 2.4
    out = np.zeros((int(SR * (d + 0.6)), 2))
    for _ in range(420):
        t = d * rng.beta(1.8, 2.2)
        f = np.clip(1500 * np.exp(rng.normal(0, 0.5)) * (0.85 + 0.3 * t / d), 450, 7000)
        dazu(out, blase(rng, f, steigt=rng.uniform(0.05, 0.5)), t * SR, 0.35 * rng.random() ** 2.2 * (1000 / f) ** 0.3, rng.uniform(-0.35, 0.35))
    k = len(out)
    t = np.arange(k) / SR
    rausch = band(rng.normal(0, 1, k), 1200, 6000) * np.clip(np.sin(np.pi * np.clip(t / d, 0, 1)), 0, 1) ** 1.5 * 0.016
    out += rausch[:, None]
    for k2 in range(3):
        dazu(out, blase(rng, rng.uniform(900, 1500), 0.018, 0.5), (d + 0.05 + 0.13 * k2) * SR, 0.3 / (k2 + 1))
    return raum(out, 0.3, 0.12)


def giessen(rng):
    """Wasser auf Erde: weiches Plätschern, das versickert, dumpfer als in der Schale."""
    d = 2.0
    out = np.zeros((int(SR * (d + 1.0)), 2))
    k = len(out)
    t = np.arange(k) / SR
    env = np.clip(t / 0.15, 0, 1) * np.where(t < d, 1, np.exp(-(t - d) / 0.22))
    for c in range(2):
        out[:, c] += band(rng.normal(0, 1, k), 300, 2600) * env * 0.05 * (1 + 0.5 * band(rng.normal(0, 1, k), None, 9) * 40).clip(0.3, 2)
    for _ in range(320):
        at = rng.uniform(0.03, d + 0.1)
        dazu(out, blase(rng, np.clip(900 * np.exp(rng.normal(0, 0.45)), 300, 3500), 0.006, 0.2), at * SR, 0.22 * rng.random() ** 2, rng.uniform(-0.5, 0.5))
    for _ in range(50):  # Erde nimmt das Wasser auf, winzige Bläschen
        dazu(out, blase(rng, rng.uniform(2500, 6000), 0.002, 0.2), (d + rng.exponential(0.3)) * SR, 0.05 * rng.random(), rng.uniform(-0.5, 0.5))
    return raum(out, 0.3, 0.1)


def glas_klopfen(rng):
    """Zweimal mit der Fingerkuppe an die Scheibe; die Erde dahinter dämpft."""
    out = np.zeros((int(SR * 0.9), 2))
    for t, g in ((0.01, 1.0), (0.20, 0.8)):
        v = rng.uniform(0.98, 1.02)
        x = eigentoene([172 * v, 415 * v, 893 * v, 1510 * v, 2470 * v], [0.045, 0.035, 0.022, 0.014, 0.008], [0.9, 0.7, 0.35, 0.18, 0.08], 0.3)
        s = band(rng.normal(0, 1, len(x)), 200, 1800) * abkling(len(x), 0.004) * 0.6
        x = x + s
        x[:48] *= np.linspace(0, 1, 48)
        dazu(out, x, t * SR, g)
    return raum(out, 0.4, 0.22, 3500)


def ablegen(rng):
    """Futtertier wird auf den Teller gelegt: leises, trockenes Tippen auf Keramik."""
    out = np.zeros((int(SR * 0.4), 2))
    x = eigentoene([1310, 2890, 4460], [0.012, 0.008, 0.005], [0.35, 0.2, 0.1], 0.12)
    x += band(rng.normal(0, 1, len(x)), 300, 1600) * abkling(len(x), 0.006) * 0.8
    x[:48] *= np.linspace(0, 1, 48)
    dazu(out, x, 0.005 * SR)
    dazu(out, x, 0.075 * SR, 0.3, 0.1)
    return raum(out, 0.3, 0.18)


def schalter(rng):
    """Kleiner Lampenschalter: Feder spannt, Kontakt schnappt."""
    out = np.zeros((int(SR * 0.3), 2))
    for t, g, v in ((0.004, 0.25, 1.25), (0.034, 1.0, 1.0)):
        x = eigentoene([640 * v, 1720 * v, 3180 * v, 5200 * v], [0.007, 0.006, 0.004, 0.002], [0.5, 0.6, 0.35, 0.2], 0.08)
        x += rng.normal(0, 1, len(x)) * abkling(len(x), 0.0012) * 0.4
        x[:12] *= np.linspace(0, 1, 12)
        dazu(out, x, t * SR, g)
    return raum(out, 0.3, 0.2)


def anstecken(rng):
    """Schlauch rutscht in die Öffnung und sitzt: kurzes Reiben, weiches Plopp."""
    out = np.zeros((int(SR * 0.9), 2))
    n = int(SR * 0.4)
    t = np.arange(n) / SR
    reib = band(rng.normal(0, 1, n), 500, 2600) * np.sin(np.pi * t / 0.4) ** 2 * (0.6 + 0.4 * np.sin(2 * np.pi * (38 * t + 30 * t * t)))
    dazu(out, reib, 0, 0.16)
    m = int(SR * 0.16)
    t = np.arange(m) / SR
    plopp = np.sin(2 * np.pi * (240 * t + 170 * t * t / 0.08)) * np.exp(-t / 0.028)
    plopp[:60] *= np.linspace(0, 1, 60)
    dazu(out, plopp, 0.40 * SR, 1.0)
    dazu(out, eigentoene([880, 1950], [0.012, 0.007], [0.3, 0.15], 0.08), 0.402 * SR, 0.7)
    return raum(out, 0.35, 0.18)


def tippen(rng):
    """Bedienung: leises Tippen auf Holz, kein Piepsen."""
    out = np.zeros((int(SR * 0.14), 2))
    x = eigentoene([420, 1080, 1900], [0.012, 0.007, 0.004], [0.8, 0.35, 0.12], 0.1)
    x[:60] *= np.linspace(0, 1, 60)
    dazu(out, x, 0.002 * SR)
    return out


def abgabe(rng):
    """Abfall mit dem Pinsel wegnehmen: zwei weiche Striche."""
    out = np.zeros((int(SR * 0.9), 2))
    for at, pan in ((0.02, -0.3), (0.42, 0.3)):
        n = int(SR * 0.32)
        t = np.arange(n) / SR
        x = band(rng.normal(0, 1, n), 1500, 7500) * np.sin(np.pi * t / 0.32) ** 1.5
        dazu(out, x, at * SR, 0.3, pan)
        for _ in range(40):
            dazu(out, korn(rng, 1.2), (at + rng.uniform(0.05, 0.3)) * SR, 0.3 * rng.random() ** 2, pan + rng.uniform(-0.3, 0.3))
    return raum(out, 0.3, 0.1)


# ------------------------------------------------------------------------------------------------ Schleifen

def krabbeln(rng, je_s, sekunden=14):
    """Viele Füße: jeder Schritt ein kaum hörbares Tippen, dazu das Schleifen der Körper."""
    n = SR * sekunden
    out = np.zeros((n, 2))
    # sechs Gruppen mit eigenem Ort und eigenem Auf und Ab, sonst klingt es wie gleichmäßiges Rauschen
    for g in range(6):
        pan = -0.8 + 1.6 * g / 5
        env = huelle_langsam(rng, n, 1.2, 5.0)
        ziel = env / env.max()
        zahl = int(je_s * sekunden / 6 / np.mean(ziel))
        at = rng.integers(0, n, zahl)
        at = at[rng.random(zahl) < ziel[at]]
        for a in at:
            dazu(out, korn(rng, rng.uniform(1.0, 2.0), 0.6), a, 0.5 * min(0.5, np.exp(rng.normal(-1.4, 0.55))), np.clip(pan + rng.normal(0, 0.15), -1, 1), True)
    for c in range(2):
        s = kreisrauschen(rng, n, lambda f: np.exp(-(np.log(f / 4500) / 0.6) ** 2))
        out[:, c] += s * huelle_langsam(rng, n, 0.7, 4) * 0.004 * np.sqrt(je_s / 100)
    return out


def zimmer(rng, sekunden=40, hoch=1.0):
    """Stilles Zimmer: tiefes, weiches Rauschen ohne Ton darin."""
    n = SR * sekunden
    gemeinsam = kreisrauschen(rng, n, lambda f: (f / 60) / (1 + (f / 60) ** 2) / (1 + (f / 420) ** 2))
    out = np.zeros((n, 2))
    for c in range(2):
        x = kreisrauschen(rng, n, lambda f: (f / 90) / (1 + (f / 90) ** 2) / (1 + (f / 700) ** 1.6))
        luft = kreisrauschen(rng, n, lambda f: 1 / (1 + (f / 2500) ** 2) * (f > 300))
        out[:, c] = (0.55 * gemeinsam + 0.75 * x) * huelle_langsam(rng, n, 9, 1.2) + 0.05 * hoch * luft
    return out


def draussen_tag(rng, sekunden=48):
    """Tag hinter dem geschlossenen Fenster: Wind in den Bäumen, dumpf."""
    n = SR * sekunden
    out = np.zeros((n, 2))
    boe = huelle_langsam(rng, n, 6, 4.5)
    for c in range(2):
        w = kreisrauschen(rng, n, lambda f: 1 / (1 + (f / 260) ** 2) * (f > 45))
        l = kreisrauschen(rng, n, lambda f: np.exp(-(np.log(f / 1100) / 0.7) ** 2))
        out[:, c] = w * boe * huelle_langsam(rng, n, 3, 1.5) + 0.22 * l * boe ** 1.8
    return out


def zirpen(rng, f, pulse, schlag):
    n = int(SR * (pulse * schlag + 0.02))
    x = np.zeros(n)
    for k in range(pulse):
        m = int(SR * schlag * 0.62)
        t = np.arange(m) / SR
        p = np.sin(2 * np.pi * (f * t - 0.5 * f * 0.35 * t * t)) * np.sin(np.pi * np.linspace(0, 1, m)) ** 1.2
        a = int(k * schlag * SR)
        x[a:a + m] += p * (0.55 + 0.45 * (k + 1) / pulse)
    return x


def grillen_nacht(rng, sekunden=48):
    """Sommernacht hinter dem Fenster: Feldgrillen (um 4,5 kHz, 3 bis 4 Schläge je Zirpen), weit weg."""
    n = SR * sekunden
    out = np.zeros((n, 2))
    for k in range(5):
        f, pan, g = rng.uniform(4150, 4800), rng.uniform(-0.8, 0.8), rng.uniform(0.25, 1.0)
        rate, schlag, pulse = rng.uniform(1.6, 2.8), rng.uniform(0.033, 0.042), int(rng.integers(3, 5))
        env = huelle_langsam(rng, n, 7, 6)
        t = rng.random()
        while t < sekunden:
            if env[int(t * SR) % n] > 0.6:
                dazu(out, zirpen(rng, f * rng.uniform(0.997, 1.003), pulse, schlag), t * SR, 0.10 * g * min(1.6, env[int(t * SR) % n]), pan, True)
            t += rng.normal(1, 0.05) / rate
    out = raum_kreis(out, 0.9, 0.4, 6000)
    for c in range(2):  # Fensterscheibe: Höhen gedämpft (im Kreis gefiltert, damit die Naht hält)
        sp = np.fft.rfft(out[:, c])
        sp /= 1 + (np.fft.rfftfreq(n, 1 / SR) / 3500) ** 2
        out[:, c] = np.fft.irfft(sp, n)
    boe = huelle_langsam(rng, n, 8, 3)
    for c in range(2):
        out[:, c] += 0.010 * boe * kreisrauschen(rng, n, lambda f: 1 / (1 + (f / 220) ** 2) * (f > 45))
    return out


def wiese(rng, sekunden=40):
    """Sommerwiese im Film: Wind im Gras, Heuschrecken, ab und zu ein Insekt."""
    n = SR * sekunden
    out = np.zeros((n, 2))
    boe = huelle_langsam(rng, n, 4, 4)
    for c in range(2):
        w = kreisrauschen(rng, n, lambda f: 1 / (1 + (f / 300) ** 1.8) * (f > 50))
        g = kreisrauschen(rng, n, lambda f: np.exp(-(np.log(f / 3800) / 0.8) ** 2))
        out[:, c] = 0.055 * w * boe + 0.018 * g * boe ** 1.7 * huelle_langsam(rng, n, 1.1, 2)
    for k in range(4):  # Heuschrecken: raue Verse aus schnellen Schlägen, 7 bis 11 kHz
        mitte, pan, g = rng.uniform(7000, 10500), rng.uniform(-0.9, 0.9), rng.uniform(0.3, 1.0)
        t = rng.uniform(0, 4)
        while t < sekunden:
            d = rng.uniform(0.9, 1.9)
            m = int(SR * d)
            tt = np.arange(m) / SR
            x = band(rng.normal(0, 1, m), mitte * 0.8, min(mitte * 1.25, 20000))
            takt = np.clip(np.sin(2 * np.pi * rng.uniform(17, 23) * tt), 0, 1) ** 0.8
            x *= takt * np.clip(tt / (0.6 * d), 0.15, 1) * np.clip((d - tt) / 0.06, 0, 1)
            dazu(out, x, t * SR, 0.03 * g, pan, True)
            t += d + rng.uniform(1.0, 6.0)
    return raum_kreis(out, 0.8, 0.12, 6000)


def summen(rng, f0, rau, sekunden=6):
    """Flügelschlag: Grundton mit Obertönen, Höhe und Stärke schwanken leicht."""
    n = SR * sekunden
    ph0 = round(f0 * sekunden) / sekunden
    z = kreisrauschen(rng, n, lambda f: 1.0 * (f < 7) / np.sqrt(f))
    drift = np.cumsum(z - z.mean()) / SR
    ph = 2 * np.pi * (ph0 * np.arange(n) / SR + f0 * 0.022 * drift)
    x = sum(np.sin(k * ph + k * k) * a for k, a in enumerate([1.0, 0.75, 0.42, 0.3, 0.17, 0.12, 0.07, 0.05], 1))
    x *= huelle_langsam(rng, n, 0.25, 1.5)
    x += rau * kreisrauschen(rng, n, lambda f: np.exp(-(np.log(f / 1800) / 0.8) ** 2)) * (0.6 + 0.4 * np.sin(ph))
    return np.stack([x, np.roll(x, 17)], 1)


# ------------------------------------------------------------------------------------------------ Ausgabe

# Diese bekommen im Spiel einen Ort im Raum, Unreal legt sie selbst nach links oder rechts
MONO = ("S_Korn", "S_Graben", "S_Rieseln", "S_Schleife_Fliege", "S_Schleife_Kaefer")


def speichern(ziel, name, x, spitze=None, rms=None):
    """spitze: höchster Wert in dBFS (Einzelklänge), rms: mittlerer Pegel in dBFS (Schleifen)."""
    x = x - x.mean(0)
    if name.startswith(MONO):
        x = x.mean(1, keepdims=True)
    if rms is not None:
        x = x * 10 ** (rms / 20) / np.sqrt(np.mean(x * x))
        m = np.abs(x).max()
        if m > 0.9:
            x = np.tanh(x / 0.9) * 0.9
        pfad = os.path.join(ziel, name + ".ogg")
        with sf.SoundFile(pfad, "w", SR, x.shape[1], format="OGG", subtype="VORBIS", compression_level=0.45) as f:
            for i in range(0, len(x), 4096):  # in Stücken: libsndfile stürzt bei sehr langen Vorbis-Blöcken ab
                f.write(x[i:i + 4096])
    else:
        x = ausklang(x * 10 ** (spitze / 20) / np.abs(x).max())
        pfad = os.path.join(ziel, name + ".wav")
        sf.write(pfad, x, SR, subtype="PCM_16")
    print("%-22s %6.2f s  %5.0f kB" % (os.path.basename(pfad), len(x) / SR, os.path.getsize(pfad) / 1024))


def main():
    ziel = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ZIEL)
    os.makedirs(ziel, exist_ok=True)
    r = lambda k: np.random.default_rng(1000 + k)
    for i in range(6):
        speichern(ziel, "S_Korn_%d" % (i + 1), korn_faellt(r(i)), -6)
        speichern(ziel, "S_Graben_%d" % (i + 1), knabbern(r(20 + i)), -6)
    for i in range(4):
        speichern(ziel, "S_Rieseln_%d" % (i + 1), rieseln(r(40 + i)), -6)
    for i in range(3):
        speichern(ziel, "S_Tropfen_%d" % (i + 1), tropfen(r(50 + i)), -6)
    speichern(ziel, "S_Wasserschale", wasser_schale(r(60)), -6)
    speichern(ziel, "S_Giessen", giessen(r(61)), -6)
    speichern(ziel, "S_Klopfen", glas_klopfen(r(62)), -6)
    speichern(ziel, "S_Ablegen", ablegen(r(63)), -6)
    speichern(ziel, "S_Schalter", schalter(r(64)), -6)
    speichern(ziel, "S_Anstecken", anstecken(r(65)), -6)
    speichern(ziel, "S_Tippen", tippen(r(66)), -6)
    speichern(ziel, "S_Pinsel", abgabe(r(67)), -6)
    # Flügelschlag: Fruchtfliege um 200/s, Marienkäfer um 85/s; Königin: Annahme 110/s
    speichern(ziel, "S_Schleife_Krabbeln", krabbeln(r(70), 45), rms=-34)
    speichern(ziel, "S_Schleife_Gewimmel", krabbeln(r(71), 420), rms=-30)
    speichern(ziel, "S_Schleife_Zimmer", zimmer(r(72)), rms=-30)
    speichern(ziel, "S_Schleife_Tag", draussen_tag(r(73)), rms=-30)
    speichern(ziel, "S_Schleife_Nacht", grillen_nacht(r(74)), rms=-34)
    speichern(ziel, "S_Schleife_Wiese", wiese(r(75)), rms=-28)
    speichern(ziel, "S_Schleife_Fliege", summen(r(76), 205, 0.10), rms=-26)
    speichern(ziel, "S_Schleife_Kaefer", summen(r(77), 85, 0.22), rms=-24)
    speichern(ziel, "S_Schleife_Koenigin", summen(r(78), 110, 0.16), rms=-24)


if __name__ == "__main__":
    main()
