# -*- coding: utf-8 -*-
"""Farne aus echter Form statt aus Bildkarten: python3 farn_backen.py   (nach biotop_backen.py, schreibt SM_Wedel_A bis C neu)
  SM_Wedel_A     Braunstieliger Streifenfarn: Rosette, runde Fiedern links und rechts eines dunklen Stiels, echt 5 bis 15 cm lang
  SM_Wedel_B, C  Blasenfarn: zweifach gefiedert, dünn, mit jungen eingerollten Wedeln und einem trockenen unten
Jedes Fiederchen ist ein einzelnes dünnes, gewölbtes Blättchen mit gekerbtem Rand. Bilder (Adern, Alter) selbst gerechnet."""
import json
import math
import os

import bpy
import numpy as np
from scipy import ndimage as nd

import backen as b
import biotop_backen as bb
import streu_backen as sb
import tiefe as t

K = 512                                                     # Bildkachel je Blattalter, 4 x 2 Kacheln
GRUEN = [(0.082, 0.140, 0.034), (0.056, 0.102, 0.029), (0.042, 0.078, 0.026), (0.102, 0.132, 0.036)]      # frisch, reif, alt, gelblich (linear)


def bilder():
    rng = np.random.default_rng(5)
    farbe, normal, maske = np.zeros((2 * K, 4 * K, 3), np.float32), np.zeros((2 * K, 4 * K, 3), np.float32), np.ones((2 * K, 4 * K, 3), np.float32)
    n = lambda *s: (lambda a: (a - a.mean()) / a.std())(nd.gaussian_filter(rng.standard_normal((K, K)), s))
    y, x = np.mgrid[0:K, 0:K] / (K - 1.0)
    q, l = (x - 0.5) / 0.45, 1 - (y - 0.04) / 0.92           # quer -1..1, längs 0 (Fuß) .. 1 (Spitze)
    a = np.abs(q)
    for k in range(8):
        z = (slice(K * (k // 4), K * (k // 4 + 1)), slice(K * (k % 4), K * (k % 4 + 1)))
        if k < 5:
            # Seitenadern: schräg nach vorn, einmal gegabelt, laufen vor dem Rand aus
            s = (l - 0.42 * a + 0.016 * n(18, 18)) * 7.5
            ast = np.abs(((s + 0.5) % 1) - 0.5) / 7.5
            gabel = np.abs(np.abs(((s + 0.5) % 1) - 0.5) - 0.24 * np.clip((a - 0.40) / 0.45, 0, 1)) / 7.5
            ader = np.exp(-(np.where(a > 0.40, gabel, ast) / 0.007) ** 2) * np.clip(1.25 - a, 0, 1)
            rippe = np.exp(-(q / (0.050 * (1.15 - 0.7 * np.clip(l, 0, 1)))) ** 2)
            zellen = 0.5 * n(1.3, 1.3) + 0.5 * n(3, 3)
            fleck = n(30, 30)
            h = -0.6 * rippe - 0.24 * ader + 0.07 * zellen + 0.35 * n(26, 26)      # Adern nur angedeutet, sonst wirkt das Blatt geprägt wie Plastik
            ton = np.array(GRUEN[k] if k < 4 else (0.098, 0.058, 0.028))[None, None] * np.exp(0.07 * zellen + 0.12 * fleck)[..., None]
            ton = ton * (1 + 0.50 * rippe + 0.24 * ader)[..., None]
            rand = np.clip((a - 0.86) / 0.14, 0, 1) * np.clip(0.4 + 0.5 * n(12, 12), 0, 1) * (0.9 if k == 2 else 0.4)
            punkt = np.clip((n(5, 5) - 2.1) * 2, 0, 1) * (1.0 if k in (2, 3) else 0.25)
            if k < 4:
                ton = ton * (1 - np.maximum(rand, punkt))[..., None] + np.array([0.110, 0.060, 0.022]) * np.maximum(rand, punkt)[..., None]
            rau = 0.62 + 0.06 * zellen
            dicke = 1 - 0.65 * np.maximum(rippe, 0.8 * ader)      # lässt im Gegenlicht so viel Licht durch
        else:
            # Stiele: 5 grün, 6 fast schwarzbraun, 7 mit Schuppen am Fuß
            faser = 0.7 * n(60, 1.5) + 0.3 * n(6, 6)
            h = 0.35 * faser
            ton = np.array([(0.105, 0.150, 0.045), (0.034, 0.019, 0.013), (0.095, 0.052, 0.024)][k - 5])[None, None] * np.exp(0.20 * faser)[..., None]
            rau = 0.55 + 0.05 * faser
            dicke = np.full_like(h, 0.35)
        gx, gy = -np.gradient(h, axis=1) * 6, np.gradient(h, axis=0) * 6
        nn = np.stack([gx, gy, np.ones_like(gx)], -1)
        farbe[z] = np.clip(ton, 0, 1) ** (1 / 2.2)
        normal[z] = nn / np.linalg.norm(nn, axis=-1, keepdims=True) * 0.5 + 0.5
        maske[z] = np.stack([np.clip(1 + 0.15 * h, 0.4, 1), np.clip(rau, 0, 1), dicke], -1)
    sb.sichern("wedel", farbe, normal, maske)


def einheit(v):
    return v / (np.linalg.norm(v) + 1e-9)


class Form:
    def __init__(self):
        self.P, self.F, self.U, self.W, self.n = [], [], [], [], 0

    def dazu(self, P, F, U, weg):
        self.P.append(P)
        self.F.append(np.asarray(F) + self.n)
        self.U.append(U)
        self.W.append(np.broadcast_to(weg, len(P)))
        self.n += len(P)

    def blatt(self, fuss, achse, seite, oben, lang, breit, kachel, form, kerben, woelb, haeng, weg, reihen=6, stumpf=0.0):
        """Fiederchen: Raster längs x quer. form: 0 eiförmig .. 1 länglich rund. kerben = Zahl der Randkerben je Seite."""
        s = np.linspace(0, 1, reihen * 2 + 1)
        rund = np.sqrt(np.clip(1 - (2 * s - 1) ** 2, 0, 1))
        ei = np.clip(s / 0.22, 0, 1) ** 0.6 * np.clip(1 - s, 0, 1) ** (0.75 - 0.35 * stumpf) * 1.22
        w = (1 - form) * ei + form * rund ** 0.62
        zahn = 1 - (0.20 if form < 0.5 else 0.09) * np.abs(np.cos(math.pi * kerben * s)) * (s > 0.08) * (s < 0.97)
        q = np.array([-1.0, 0, 1.0])                       # mehr Stücke quer werden beim Vereinfachen in Nanite zu Zacken
        S, Q = np.meshgrid(s, q, indexing="ij")
        B = (0.5 * breit * w * zahn)[:, None] * np.where(np.abs(q) > 0.9, 1.0, 1 / zahn[:, None] ** 0.5)
        hoch = -woelb * breit * (Q ** 2) + 0.05 * breit * np.abs(Q) * (1 - np.abs(Q)) * 4 - haeng * lang * S ** 2
        P = fuss + achse * (S * lang)[..., None] + seite * (B * Q)[..., None] + oben * hoch[..., None]
        m = len(q)
        i, j = np.meshgrid(np.arange(len(s) - 1), np.arange(m - 1), indexing="ij")
        o = (i * m + j).ravel()
        F = np.r_[np.c_[o, o + 1, o + m + 1], np.c_[o, o + m + 1, o + m]]
        U = np.stack([(kachel % 4 + 0.5 + 0.45 * Q * (B / (0.5 * breit * np.maximum(w, 0.05))[:, None])) / 4, 1 - (kachel // 4 + 1 - (0.04 + 0.92 * S)) / 2], -1)
        self.dazu(P.reshape(-1, 3), F, U.reshape(-1, 2), weg)

    def rohr(self, P, R, kachel, seiten=5, weg=0.0):
        P, R = np.asarray(P), np.asarray(R)
        T = np.gradient(P, axis=0)
        T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9
        n = np.cross(T[0], (0.3, 0.9, 0.2))
        ringe, U = [], []
        for i in range(len(P)):
            n = einheit(n - T[i] * (n @ T[i]))
            m = np.cross(T[i], n)
            w = np.arange(seiten + 1) / seiten * 2 * math.pi
            ringe.append(P[i] + R[i] * (np.cos(w)[:, None] * n + np.sin(w)[:, None] * m))
            U.append(np.c_[(kachel % 4 + 0.05 + 0.9 * np.arange(seiten + 1) / seiten) / 4, np.full(seiten + 1, 1 - (kachel // 4 + 0.95 - 0.9 * i / (len(P) - 1)) / 2)])
        s = seiten + 1
        i, j = np.meshgrid(np.arange(len(P) - 1), np.arange(seiten), indexing="ij")
        o = (i * s + j).ravel()
        self.dazu(np.concatenate(ringe), np.r_[np.c_[o, o + 1, o + s + 1], np.c_[o, o + s + 1, o + s]], np.concatenate(U), weg)


def bogen(rng, kurs, lang, auf, ab, n=40, fuss=0.05):
    """Mittelachse eines Wedels: steigt mit Winkel auf und neigt sich zur Spitze auf ab (Bogenmaß)."""
    s = np.linspace(0, 1, n)
    el = auf + (ab - auf) * s ** 1.35
    az = kurs + rng.normal(0, 0.30) * s ** 2 + 0.05 * np.sin(5 * s + rng.random() * 6)
    d = np.c_[np.cos(el) * np.cos(az), np.cos(el) * np.sin(az), np.sin(el)]
    P = np.cumsum(np.r_[np.zeros((1, 3)), d[:-1]], axis=0) * lang / (n - 1) + np.array([math.cos(kurs), math.sin(kurs), 0]) * fuss
    P[:, 2] = np.maximum(P[:, 2], 0.05 + 0.10 * np.sin(3.1 * s))
    return P, d


def gerahmt(P, d, i):
    k = min(int(i), len(P) - 2)
    f = i - k
    a = einheit(d[k])
    s = np.cross(a, (0, 0, 1.0))
    s = einheit(s if np.linalg.norm(s) > 0.05 else np.array([1.0, 0, 0]))
    return P[k] * (1 - f) + P[k + 1] * f, a, s, np.cross(s, a)


def streifenfarn(seed, wedel=15, lang=2.2):
    rng = np.random.default_rng(seed)
    f = Form()
    for w in range(wedel):
        kurs, alt = w * 2.39996 + rng.normal(0, 0.25), w / wedel                 # außen und unten die alten
        L = lang * rng.uniform(0.62, 1.0) * (0.75 + 0.25 * (1 - abs(2 * alt - 0.9)))
        tot = w < 2
        P, d = bogen(rng, kurs, L, (0.35 if tot else 0.55 + 0.75 * alt) + rng.normal(0, 0.08), -0.75 if tot else -0.35 + 0.6 * alt)
        n = len(P)
        f.rohr(P, 0.014 * (1 - 0.75 * np.linspace(0, 1, n)), 6)
        paare = int(rng.integers(21, 29))
        for k in range(paare):
            s = 0.12 + 0.86 * (k + 0.5) / paare
            for seite in (-1, 1):
                if rng.random() < (0.30 if tot else 0.02 + 0.10 * (1 - alt)):
                    continue                                                      # abgefallene Fiedern gehören dazu
                p, a, q, o = gerahmt(P, d, (s + seite * 0.006 + rng.normal(0, 0.002)) * (n - 1))
                g = L * 0.112 * min(1, 0.55 + 2.2 * (s - 0.12)) * (1 - 0.72 * max(0, (s - 0.45) / 0.55) ** 1.6) * rng.uniform(0.88, 1.10)
                nick = rng.normal(0.05, 0.16) + (0.5 if tot else 0)
                x = einheit(q * seite * math.cos(nick) - o * math.sin(nick) + a * (0.22 + rng.normal(0, 0.10)))
                y = einheit(np.cross(np.cross(x, a), x))
                hoch = einheit(np.cross(y, x) * (1 if np.cross(y, x) @ o > 0 else -1))
                kachel = 4 if tot or rng.random() < 0.015 else int(rng.choice([0, 1, 2, 3], p=[.15 + .5 * alt, .55 - .25 * alt, .25 - .20 * alt, .05 - .05 * alt]))
                f.blatt(p, x, y, hoch, g, g * rng.uniform(0.58, 0.68), kachel, 1.0, 6, rng.uniform(-0.02, 0.14) + (0.25 if tot else 0), rng.uniform(0.0, 0.14), min(1, s * 1.1), 6)
    return f


def blasenfarn(seed, wedel=7, lang=2.7, jung=2):
    rng = np.random.default_rng(seed)
    f = Form()
    for w in range(wedel):
        kurs, alt = w * 2.39996 + rng.normal(0, 0.3), w / wedel
        L = lang * rng.uniform(0.70, 1.0)
        tot = w == 0
        P, d = bogen(rng, kurs, L, 0.30 if tot else 0.75 + 0.55 * alt + rng.normal(0, 0.08), -0.7 if tot else -0.40 + 0.45 * alt)
        n = len(P)
        f.rohr(P, 0.018 * (1 - 0.8 * np.linspace(0, 1, n)), 7 if tot else 5)
        paare = 15
        for k in range(paare):
            s = 0.24 + 0.74 * ((k + 0.5) / paare) ** 0.92
            u = (s - 0.24) / 0.76
            for seite in (-1, 1):
                if tot and rng.random() < 0.35:
                    continue
                p, a, q, o = gerahmt(P, d, min(0.995, s + seite * 0.008) * (n - 1))
                FL = L * 0.27 * min(1.0, 0.72 + 1.5 * u) * (1 - u) ** 0.85 * rng.uniform(0.9, 1.08) + 0.02 * L
                nick = rng.normal(0.10, 0.10) + (0.15 if tot else 0)
                x = einheit(q * seite * math.cos(nick) - o * math.sin(nick) + a * (0.42 + 0.5 * u))
                y = einheit(a - x * (a @ x))
                z = np.cross(y, x)
                z = einheit(z if z @ o > 0 else -z)
                kipp, bug = rng.normal(0, 0.30), rng.normal(0.10, 0.13)       # jede Fieder steht und biegt sich anders, sonst sieht es aus wie ein Raster
                y, z = y * math.cos(kipp) + z * math.sin(kipp), z * math.cos(kipp) - y * math.sin(kipp)
                # Fieder: eigene Achse, hängt zur Spitze leicht, Fiederchen wechseln sich ab
                m = max(3, int(round(9 * (FL / (0.27 * L)) ** 0.7)))
                r = np.linspace(0, 1, 7)
                biege = rng.uniform(0.02, 0.22)
                A = p + x * (r * FL)[:, None] - z * (biege * FL * r ** 2)[:, None] + a * (bug * FL * r ** 2)[:, None]
                weg = min(1.0, 0.3 + s)
                f.rohr(A, 0.006 * (1 - 0.7 * r), 7 if tot else 5, 3, weg)
                kachel = 4 if tot else int(rng.choice([0, 1, 2, 3], p=[.20 + .45 * alt, .50 - .2 * alt, .25 - .20 * alt, .05 - .05 * alt]))
                for j in range(m):
                    e = float(np.clip((j + 0.6 + rng.normal(0, 0.16)) / (m + 0.2), 0.02, 0.98))
                    g = FL * 0.36 * (1 - e) ** 0.62 * min(1, 0.8 + e) * rng.uniform(0.9, 1.1) + 0.012
                    i = e * 6
                    c = A[int(i)] * (1 - i % 1) + A[min(6, int(i) + 1)] * (i % 1)
                    ax = einheit(x - z * 2 * biege * e)
                    for h in (-1, 1):
                        if rng.random() < 0.035:
                            continue
                        g_ = g * rng.uniform(0.74, 1.24)
                        xx = einheit(y * h + ax * (0.55 + 0.35 * e + rng.normal(0, 0.17)) - z * rng.normal(0.10, 0.26))
                        yy = einheit(np.cross(np.cross(xx, ax), xx))
                        zz = np.cross(yy, xx)
                        zz = einheit(zz if zz @ z > 0 else -zz)
                        f.blatt(c + ax * rng.normal(0, 0.10) * g, xx, yy, zz, g_, g_ * rng.uniform(0.50, 0.70), kachel if rng.random() < 0.8 or tot else int(rng.integers(0, 4)), 0.15, 4, rng.uniform(-0.05, 0.16) + (0.3 if tot else 0), rng.uniform(0, 0.2), weg, 4)
                g = FL * 0.10 + 0.015
                f.blatt(A[-1], einheit(A[-1] - A[-2]), y, z, g, 0.5 * g, kachel, 0.15, 3, 0.05, 0.1, weg, 4)
    for w in range(jung):                                                         # eingerollte junge Wedel, mit braunen Schuppen
        kurs, L = rng.random() * 6.28, lang * rng.uniform(0.28, 0.48)
        s = np.linspace(0, 1, 70)
        el = 1.45 - np.where(s > 0.45, (np.maximum(s - 0.45, 0) / 0.55) ** 1.25 * 11.5, 0)
        schritt = np.where(s > 0.45, 1 - 0.80 * (s - 0.45) / 0.55, 1.0)
        d = np.c_[np.cos(el) * math.cos(kurs), np.cos(el) * math.sin(kurs), np.sin(el)] * schritt[:, None]
        P = np.cumsum(d, axis=0) * L / 40 + 0.05 * np.array([math.cos(kurs), math.sin(kurs), 0])
        f.rohr(P, 0.026 * (1 - 0.65 * s) * (1 + 0.15 * np.sin(s * 160)), 5, 6)
        quer = np.array([-math.sin(kurs), math.cos(kurs), 0])
        for k in range(24):                                                       # Stummel der Fiedern an der Schnecke
            i = int(30 + 39 * k / 24)
            for h in (-1, 1):
                a = einheit(d[i])
                f.blatt(P[i], einheit(quer * h + a * 0.8), a, np.cross(a, quer), 0.06 * (1.2 - k / 30), 0.035, 0, 0.6, 2, 0.4, 0.3, 0.2, 3)
        for k in range(26):
            i = int(rng.integers(0, 40))
            r = einheit(rng.normal(size=3) * (1, 1, 0.3) + (0, 0, 0.8))
            f.blatt(P[i], r, einheit(np.cross(r, (0.2, 0.3, 1))), einheit(rng.normal(size=3)), rng.uniform(0.04, 0.08), 0.014, 7, 0, 1, 0, 0.3, 0.1, 2)
    return f


def fertig(name, f, mass):
    P, F, U, W = np.concatenate(f.P), np.concatenate(f.F), np.concatenate(f.U), np.concatenate(f.W)
    P = P * (mass / np.ptp(P, axis=0)[:2].max())
    hoch = P[:, 2].max()
    N = t._normalen(P, F)
    licht = np.maximum(t._himmel(P, N, F, 10, 0.6 * hoch, 0.006), t._himmel(P, -N, F, 10, 0.6 * hoch, 0.006))
    ab = np.hypot(P[:, 0], P[:, 1]) / (0.5 * mass)
    me = t._mesh("farn", P, F, U, np.c_[0.30 + 0.70 * licht, np.clip(W * ab, 0, 1), np.clip(P[:, 2] / hoch, 0, 1) ** 1.6])
    bb.schreiben(name, me, "wedel")


if __name__ == "__main__":
    bpy.ops.wm.open_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
    bilder()
    fertig("SM_Wedel_A", streifenfarn(3), 4.0)
    fertig("SM_Wedel_B", blasenfarn(4), 3.8)
    fertig("SM_Wedel_C", blasenfarn(9, 9, 2.7, 3), 4.2)
    p = os.path.join(b.OUT, "deko.json")
    alles = json.load(open(p, encoding="utf-8"))
    alles.update(bb.fertig)
    json.dump(alles, open(p, "w", encoding="utf-8"), indent=1, sort_keys=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
