# -*- coding: utf-8 -*-
"""Film-Ameisen (Lasius niger) für das Intro: anatomisch geformte Körperteile mit Nähten, Platten, Gelenken und echter Behaarung.
Formen entstehen als Abstandsfelder (numpy) und werden als npz zwischengespeichert; Blender liest sie in szene.py.
Achsen der Teile wie AntMeshKit: x Seite, y oben, z vorne, cm bei Größe 1; gleiche Ursprünge, damit die Bewegungsdaten passen."""
import os

import numpy as np
from skimage.measure import marching_cubes

CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "zwischen")
VERSION = 1


# ------------------------------------------------------------------ Werkzeug
def prof(z, keys):
    """weiche Kurve durch (z, Wert)"""
    from scipy.interpolate import PchipInterpolator
    k = np.array(keys, float)
    f = PchipInterpolator(k[:, 0], k[:, 1], extrapolate=False)
    return np.nan_to_num(f(np.clip(z, k[0, 0], k[-1, 0])))


def ell(P, c, r, rot=None):
    q = P - np.asarray(c, np.float32)
    if rot is not None:
        q = q @ np.asarray(rot, np.float32)
    r = np.asarray(r, np.float32)
    a = np.sqrt(((q / r) ** 2).sum(-1))
    b = np.sqrt(((q / (r * r)) ** 2).sum(-1)) + 1e-9
    return a * (a - 1.0) / b


def caps(P, a, b, ra, rb):
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    d = b - a
    t = np.clip(((P - a) @ d) / (d @ d), 0, 1)
    return np.linalg.norm(P - a - t[..., None] * d, axis=-1) - (ra + (rb - ra) * t)


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def smax(a, b, k):
    return -smin(-a, -b, k)


def g(x, w):
    return np.exp(-(x / w) ** 2)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def rotx(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def roty(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rotz(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


class Netz:
    def __init__(s):
        s.v, s.n, s.f, s.c = [], [], [], []
        s.haar = []

    def add(s, v, n, f, c):
        o = sum(len(x) for x in s.v)
        s.v.append(np.asarray(v, np.float32)); s.n.append(np.asarray(n, np.float32)); s.f.append(np.asarray(f) + o)
        c = np.asarray(c, np.float32)
        s.c.append(np.broadcast_to(c, (len(v), 4)).copy() if c.ndim == 1 else c)
        return s

    def feld(s, lo, hi, h, f, maske=(0, 0, 0, 0)):
        ax = [np.arange(l, u + h, h, dtype=np.float32) for l, u in zip(lo, hi)]
        G = np.stack(np.meshgrid(*ax, indexing="ij"), -1)
        d = f(G).astype(np.float32)
        v, fa, n, _ = marching_cubes(d, 0.0, spacing=(h, h, h))
        v = v + np.array(lo)
        e = h * 0.5
        gr = np.stack([f(v + np.eye(3)[k] * e) - f(v - np.eye(3)[k] * e) for k in range(3)], -1)
        gr /= np.linalg.norm(gr, axis=1, keepdims=True) + 1e-12
        # Umlauf nach außen
        a, b, c = v[fa[:, 0]], v[fa[:, 1]], v[fa[:, 2]]
        if (np.cross(b - a, c - a) * gr[fa[:, 0]]).sum() < 0:
            fa = fa[:, ::-1]
        return s.add(v, gr, fa, maske(v, gr) if callable(maske) else maske)

    def rohr(s, C, R, seg, maske, up=(0, 1, 0), kappen=True):
        """Schlauch entlang der Punkte C, R = Radien (n,) oder (n,2)"""
        C = np.asarray(C, float); R = np.asarray(R, float)
        if R.ndim == 1:
            R = np.stack([R, R], 1)
        T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-12
        S = np.cross(np.asarray(up, float), T[0])
        if np.linalg.norm(S) < 1e-6:
            S = np.cross([1, 0, 0], T[0])
        L = []
        for t in T:
            S = S - t * (S @ t); S /= np.linalg.norm(S); L.append(S)
        L = np.array(L); U = np.cross(T, L)
        a = np.linspace(0, 2 * np.pi, seg, endpoint=False)
        v = C[:, None] + L[:, None] * (R[:, :1, None] * np.cos(a)[None, :, None]) + U[:, None] * (R[:, 1:, None] * np.sin(a)[None, :, None])
        n = L[:, None] * np.cos(a)[None, :, None] / np.maximum(R[:, :1, None], 1e-6) + U[:, None] * np.sin(a)[None, :, None] / np.maximum(R[:, 1:, None], 1e-6)
        n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-12
        rm = R.mean(1); ds = np.linalg.norm(np.gradient(C, axis=0), axis=1) + 1e-9
        n = n - T[:, None] * (np.gradient(rm) / ds)[:, None, None]
        n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-12
        m = len(C)
        i, k = np.meshgrid(np.arange(m - 1), np.arange(seg), indexing="ij")
        p, q = i * seg + k, i * seg + (k + 1) % seg
        f = np.concatenate([np.stack([p, q, q + seg], -1).reshape(-1, 3), np.stack([p, q + seg, p + seg], -1).reshape(-1, 3)])
        mk = np.repeat(np.asarray(maske, float), seg, 0) if np.ndim(maske) == 2 else maske
        return s.add(v.reshape(-1, 3), n.reshape(-1, 3), f, mk)

    def fertig(s):
        s.v, s.n, s.f, s.c = np.concatenate(s.v), np.concatenate(s.n), np.concatenate(s.f), np.concatenate(s.c)
        return s

    def haare(s, zahl, laenge, heben, dick, wohin=None, wo=None, streu=0.35, saat=1, biegen=0.35, richtung=(0, 0, -1)):
        """Haare auf der Oberfläche: heben = Winkel über der Haut (rad), richtung = Strich, wo(v, n) = Dichte 0..1"""
        r = np.random.default_rng(saat)
        a, b, c = s.v[s.f[:, 0]], s.v[s.f[:, 1]], s.v[s.f[:, 2]]
        fl = np.linalg.norm(np.cross(b - a, c - a), axis=1)
        mi = (a + b + c) / 3; nn = s.n[s.f[:, 0]]
        if wo is not None:
            fl = fl * np.clip(wo(mi, nn, s.c[s.f[:, 0]]), 0, 1)
        i = r.choice(len(fl), zahl, p=fl / fl.sum())
        u, w = r.random((2, zahl)); q = u + w > 1; u[q], w[q] = 1 - u[q], 1 - w[q]
        p = a[i] + (b - a)[i] * u[:, None] + (c - a)[i] * w[:, None]
        n = nn[i]
        d = np.broadcast_to(np.asarray(richtung, float), n.shape) if wohin is None else wohin(p)
        t = d - n * (d * n).sum(1, keepdims=True); t /= np.linalg.norm(t, axis=1, keepdims=True) + 1e-9
        bi = np.cross(n, t)
        w = r.normal(0, streu, zahl)[:, None]
        t = t * np.cos(w) + bi * np.sin(w)
        he = np.clip(heben * (1 + r.normal(0, 0.25, zahl)), 0.04, 1.5)[:, None]
        L = laenge * np.clip(1 + r.normal(0, 0.25, zahl), 0.4, 1.8)[:, None]
        K = []
        x = p - n * laenge * 0.04
        for j in range(5):
            K.append(x)
            e = he * (1 - biegen * j / 3.0)
            x = x + (t * np.cos(e) + n * np.sin(e)) * L / 4
        s.haar.append((np.stack(K, 1).astype(np.float32), np.broadcast_to(np.array([1, .9, .7, .45, .08]) * dick, (zahl, 5)).astype(np.float32)))
        return s


# Masken: R = helle Gelenkhaut/Plattenrand, G = Auge, B = Punktauge, A = Beine, Fühler, Kiefer (rotbraun, durchscheinend)
BODY, AUGE, OCEL, BEIN = (0, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)


# ------------------------------------------------------------------ Kopf
def kopf(art):
    s = Netz()
    m = {"k": .92, "a": 1.05, "m": 0.62}[art]       # Königin, Arbeiterin, Männchen: Größe
    B = [(-.047, 0), (-.044, .022), (-.038, .0345), (-.026, .0415), (-.010, .0425), (.006, .0405), (.020, .0365), (.031, .0315), (.039, .025), (.045, .015), (.048, 0)]
    if art == "m":
        B = [(-.047, 0), (-.042, .024), (-.030, .037), (-.010, .041), (.006, .036), (.020, .029), (.031, .024), (.039, .018), (.045, .010), (.048, 0)]
    if art == "k":                                   # von oben breit und hinten kantig, nach vorn schmaler: sonst liest sich der Kopf als Kugel
        B = [(-.047, 0), (-.0465, .028), (-.043, .0395), (-.033, .0455), (-.016, .0455), (.004, .0410), (.020, .0340), (.031, .0280), (.039, .0220), (.045, .014), (.048, 0)]
    O = [(-.047, 0), (-.043, .0105), (-.034, .0200), (-.020, .0255), (-.004, .0270), (.012, .0250), (.026, .0205), (.037, .0145), (.044, .0085), (.048, 0)]
    U = [(-.047, 0), (-.043, .0085), (-.034, .0165), (-.018, .0215), (.000, .0225), (.018, .0190), (.032, .0135), (.042, .0075), (.048, 0)]

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        w0 = np.maximum(prof(np.clip(z, -.047, .048), B), 1e-4)
        zz = z - (.0130 if art == "k" else .0065) * np.clip(1 - (x / .036) ** 2, 0, 1) * step(-.012, -.040, z)      # Hinterrand eingebuchtet
        w = np.maximum(prof(zz, B), 6e-4); o = np.maximum(prof(zz, O), 5e-4); u = np.maximum(prof(zz, U), 5e-4)
        h = np.where(y > 0, o, u)
        nn = 2.6 if art == "k" else 2.35
        d = ((np.abs(x) / w) ** nn + (np.abs(y) / h) ** nn) ** (1 / nn)
        d = (d - 1) * np.minimum(w, h) * .9
        d = np.maximum(d, np.maximum(-.047 - zz, zz - .048))
        oben = step(.0, .008, y)
        ax = np.abs(x)
        # Clypeus: gewölbte Platte mit Naht und Mittelkiel
        cl = z - (.0215 + .55 * np.maximum(ax - .004, 0))               # hintere Naht: ^-förmig
        rand = .0185 + .10 * (.045 - z)
        innen = step(-.001, .003, cl) * step(rand + .002, rand - .002, ax)
        d = d - oben * innen * (.0016 + .0009 * g(ax, .0022) + .0016 * g(ax, .010))
        d = d + oben * .0011 * g(cl, .0009) * step(rand + .004, rand, ax)
        d = d + oben * .0009 * g(ax - rand, .0009) * step(-.002, .002, cl)
        # Stirnleisten + Fühlergruben
        fx, fz = .0125 + .15 * (.020 - z), .0165
        d = d - oben * .0022 * g(ax - fx + .0012, .0014) * step(.004, .009, z) * step(.0235, .018, z)
        gr = np.sqrt((ax - .0165) ** 2 + ((z - fz) / 1.15) ** 2)
        d = d + oben * .0034 * g(gr, .0042)
        # Stirnfurche, Scheitel
        d = d + oben * .0006 * g(ax, .0008) * step(-.012, .0, z) * step(.02, .012, z)
        # Kieferansatz vorne außen
        d = smin(d, ell(P * np.array([0, 1, 1]) + np.stack([ax, 0 * ax, 0 * ax], -1), (.0225, -.002, .034), (.0085, .0085, .0085)), .005)
        # Kehlnaht, Mundfeld unten
        d = d + step(0, -.008, y) * .0010 * g(ax, .0010) * step(.02, .0, z)
        d = d + step(0, -.006, y) * .0030 * g(ax, .010) * g(z - .030, .010)
        # Augenrand
        au = np.sqrt(((z + .004) / .0135) ** 2 + ((y - .006) / .0100) ** 2)
        d = d + .0010 * g(au - 1.08, .10) * step(.02, .03, ax)
        return d
    s.feld((-.052, -.032, -.052), (.052, .036, .053), .00075, f)
    # Facettenaugen
    ar = {"k": (.0112, .0130, .0162), "a": (.0050, .0080, .0105), "m": (.0085, .0145, .0170)}[art]
    for sd in (-1, 1):
        R = roty(sd * -.10) @ rotz(sd * .28)
        s.feld(np.array([sd * .0385, .0055, -.004]) - .02, np.array([sd * .0385, .0055, -.004]) + .02, .0005, lambda P: ell(P, (sd * (.0402 if art == "k" else .0378), .0118 if art == "k" else .0060, -.004), ar, R), AUGE)
    if art != "a":
        for x, z in ((0, -.0135), (-.0066, -.0215), (.0066, -.0215)):
            y = float(prof(np.array(z), O)) - .0008
            s.feld((x - .005, y - .005, z - .005), (x + .005, y + .005, z + .005), .00022, lambda P: ell(P, (x, y, z), (.0024, .0019, .0024)), OCEL)
    # Taster unter dem Kopf
    t = np.linspace(0, 1, 28)
    for sd in (-1, 1):
        for L, x0, w, r in ((.052, .0085, .5, .00105), (.026, .0040, .25, .0009)):
            C = np.stack([sd * (x0 + .006 * t * w), -.0125 - .010 * np.sin(t * 2.4), .036 - L * t + .006 * np.sin(t * 3)], 1)
            s.rohr(C, r * (.75 + .35 * np.abs(np.sin(t * np.pi * 5)) ** .5) * np.clip((1 - t) * 14, 0, 1) ** .5, 10, BEIN)
    s.fertig()
    s.haare(4500, .0046, .13, .00012, wo=lambda p, n, c: (c[:, 1] + c[:, 2] + c[:, 3] < .5) * 1., richtung=(0, 0, -1), saat=3)
    s.haare(150, .0115, .95, .00025, wo=lambda p, n, c: (c[:, 1:].sum(1) < .5) * step(.0, .012, p[:, 1]), saat=4, biegen=.5)
    s.haare(60, .013, .75, .00024, wo=lambda p, n, c: (c[:, 1:].sum(1) < .5) * step(.036, .043, p[:, 2]), saat=5, richtung=(0, 0, 1), biegen=-.2)
    s.haare(60, .009, .9, .00023, wo=lambda p, n, c: (c[:, 1:].sum(1) < .5) * step(-.006, -.014, p[:, 1]), saat=6)
    if art == "m":
        s.v = s.v * m; s.haar = [(k * m, w * .8) for k, w in s.haar]
    elif art == "a":
        s.v = s.v * m; s.haar = [(k * m, w) for k, w in s.haar]
    return s


def kiefer():
    """rechter Oberkiefer (x > 0), Länge 1 entlang +z, Innenkante mit Zähnen bei x < 0"""
    s = Netz()

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        # Umriss in der Ebene x-z: außen gebogen, innen gerade Kaukante
        aussen = .20 - .62 * np.clip(z - .25, 0, 1) ** 2
        zahn = .055 * np.abs(((z * 8.5) % 1) - .5) * 2 * step(.40, .50, z) * (.6 + .7 * z)
        innen = -.10 - .42 * step(.18, .52, z) + .20 * step(.62, 1.02, z) + zahn - .06 * step(.86, 1.0, z)
        d = np.maximum(np.maximum(x - aussen, innen - x), np.maximum(-z - .05, z - 1.03))
        dick = .155 - .095 * step(.1, .95, z) - .05 * step(aussen - .35, innen, x)
        m_ = .10 * (z - .3) ** 2
        return smax(d, np.abs(y + m_) - dick, .07)
    s.feld((-.62, -.3, -.1), (.35, .3, 1.1), .014, f, BEIN)
    s.fertig()
    s.haare(110, .13, .6, .0038, saat=9, richtung=(0, 0, 1), wo=lambda p, n, c: step(-.25, 0, p[:, 0]))
    return s


# ------------------------------------------------------------------ Brust
def huefte(P, sd, a, b, r):
    a = np.array(a, float) * [sd, 1, 1]; b = np.array(b, float) * [sd, 1, 1]
    return caps(P, a, b, r, r * .62)


HUEFTEN = [((.0125, -.004, .034), (.0165, -.020, .0400), .0092), ((.0140, -.006, .004), (.0200, -.019, .0050), .0080), ((.0125, -.004, -.022), (.0190, -.018, -.0240), .0084)]


def brust(art):
    s = Netz()
    if art == "a":
        def f(P):
            x, y, z = P[..., 0], P[..., 1], P[..., 2]
            ax = np.abs(x)
            pro = ell(P, (0, .010, .036), (.0285, .0265, .0300))
            hals = caps(P, (0, .003, .050), (0, .004, .070), .0150, .0085)
            mes = ell(P, (0, .012, .012), (.0225, .0265, .0230))
            seite = ell(P, (0, -.002, .004), (.0215, .0170, .0300))
            prop = ell(P, (0, .006, -.030), (.0215, .0225, .0260), rotx(-.35))
            d = smin(smin(pro, hals, .008), mes, .003)
            d = smin(smin(d, seite, .006), prop, .0045)
            d = d + .0016 * g(z - .0205 + .30 * (y - .02), .0012) + .0018 * g(z + .0085 - .12 * (y - .01), .0015)
            d = d + .0010 * g(y + .001 - .5 * (z - .01), .0010) * step(.012, .018, ax) * step(-.02, 0, z) * step(.03, .02, z)
            d = smin(d, caps(P, (0, .001, -.045), (0, .001, -.062), .0105, .0060), .005)
            return d
        s.feld((-.036, -.030, -.068), (.036, .046, .076), .0008, f)
    else:
        k = 1.0 if art == "k" else .80

        def f(P):
            x, y, z = P[..., 0], P[..., 1], P[..., 2]
            ax = np.abs(x)
            pro = ell(P, (0, .012, .046), (.0385, .0290, .0210), rotx(-.45))
            hals = caps(P, (0, .001, .052), (0, .003, .072), .0165, .0085)
            scut = ell(P, (0, .0235, .0130), (.0395, .0300, .0410), rotx(.06))
            scut = smax(scut, y - .0505 - .10 * (z - .01), .010)           # Rückenschild oben abgeflacht
            seite = ell(P, (0, .006, .004), (.0385, .0280, .0430))
            unten = ell(P, (0, -.006, .006), (.0260, .0150, .0400))
            schild = ell(P, (0, .0290, -.0400), (.0290, .0195, .0190), rotx(-.15))
            prop = ell(P, (0, .008, -.054), (.0335, .0290, .0310), rotx(-.55))
            d = smin(smin(pro, hals, .008), seite, .004)
            d = smin(d, unten, .008)
            d = smin(d, scut, .0022)
            d = smin(d, prop, .0085)
            d = smin(d, ell(P, (0, .0170, -.0240), (.0365, .0255, .0370)), .0075)
            d = smin(d, schild, .0030)
            # Nähte: Mittellinie und Seitenlinien des Rückenschilds, Naht vor dem Schildchen, Seitenplatten
            ob = step(.034, .042, y)
            d = d + ob * (.0006 * g(ax, .0007) * step(.010, .025, z) + .0007 * g(ax - .0165 - .05 * z, .0008) * step(.028, .0, z) * step(-.028, -.018, z))
            d = d + .0017 * g(z + .0265 - .10 * ax, .0014) * step(.020, .032, y) * step(.036, .030, ax)
            d = d + .0014 * g(z + .0560 - .15 * (y - .02), .0013) * step(.014, .022, y)
            sei = step(.018, .026, ax)
            d = d + sei * .0014 * g(y - .0060 - .42 * z, .0012) * step(-.030, -.022, z) * step(.034, .026, z)
            d = d + sei * .0014 * g(z + .0290 + .25 * (y - .01), .0013) * step(.030, .020, y)
            d = d + sei * .0013 * g(z - .0320 + .55 * (y - .01), .0013) * step(.034, .024, y)
            d = d + sei * .0022 * g(np.hypot(z + .052, y - .010), .0020)       # Atemloch
            d = smin(d, caps(P, (0, .001, -.066), (0, .001, -.092), .0135, .0070), .007)
            return d
        s.feld((-.046, -.030, -.100), (.046, .062, .078), .00085, f)
        # Flügelschüppchen (Tegula) und Flügelwurzeln
        for sd in (-1, 1):
            s.feld((sd * .037 - .012, .022, .002), (sd * .037 + .012, .046, .026), .0005, lambda P: ell(P, (sd * .0365, .0330, .0140), (.0040, .0052, .0068), rotz(sd * .5)), (.15, 0, 0, .6))
            s.feld((sd * .034 - .012, .020, -.016), (sd * .034 + .012, .046, .012), .0006,
                   lambda P: smin(ell(P, (sd * .0350, .0325, .0030), (.0034, .0030, .0050)), ell(P, (sd * .0330, .0300, -.0065), (.0030, .0026, .0040)), .002), (.35, 0, 0, .8))
    zs = 1.0 if art == "a" else 1.0
    for a, b, r in HUEFTEN:
        for sd in (-1, 1):
            if art != "a":
                a2, b2, r2 = (a[0] + .004, a[1] - .004, a[2]), b, r * 1.12
            else:
                a2, b2, r2 = a, b, r
            c = np.array(b2) * [sd, 1, 1]
            lo = np.minimum(np.array(a2) * [sd, 1, 1], c) - .014
            hi = np.maximum(np.array(a2) * [sd, 1, 1], c) + .014
            s.feld(lo, hi, .0006, lambda P: huefte(P, sd, a2, b2, r2), (0, 0, 0, .45))
            d = c + [sd * .0022, -.0010, 0]
            s.feld(d - .008, d + .008, .0005, lambda P: ell(P, d, (.0050, .0044, .0046)), (.25, 0, 0, .8))
    s.fertig()
    lm = .0047
    s.haare(9000 if art != "a" else 4000, .0052, .13, .00013, wo=lambda p, n, c: (c[:, 3] < .7) * 1., saat=11)
    s.haare(260 if art != "a" else 90, .0125, 1.0, .00025, wo=lambda p, n, c: (c[:, 3] < .3) * step(.018, .034, p[:, 1]), saat=12, biegen=.55)
    s.haare(90, .008, .8, .00016, wo=lambda p, n, c: (c[:, 3] > .3) * 1., saat=13, richtung=(0, -1, 0))
    if art == "k":                                  # der Rücken der Königin ist breiter als ihr Kopf: darin sitzen die Flugmuskeln
        q = lambda p: p * np.stack([1 + .20 * step(-.006, .014, p[..., 1]), 1 + .10 * step(0, .02, p[..., 1]), 0 * p[..., 0] + 1], -1)
        s.v = q(s.v); s.haar = [(q(h), w) for h, w in s.haar]
    if art == "m":
        s.v = s.v * k; s.haar = [(h * k, w * .85) for h, w in s.haar]
    return s


def stiel():
    s = Netz()

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        kn = caps(P, (0, -.004, -.013), (0, -.003, .014), .0062, .0066)
        z0 = .0025 - .10 * (y + .004)
        breit = prof(y, [(-.012, .0100), (-.004, .0135), (.008, .0180), (.018, .0185), (.026, .0150), (.031, .0)])
        kante = .0290 - .0030 * g(x, .0070)
        dick = .0062 - .0022 * step(-.004, .028, y)
        sch = smax(smax(np.abs(z - z0) - dick, np.abs(x) - np.maximum(breit, .0005), .003), smax(y - kante, -.012 - y, .003), .0025)
        return smin(kn, sch, .005)
    s.feld((-.024, -.016, -.022), (.024, .034, .024), .0006, f)
    s.fertig()
    s.haare(900, .0036, .2, .00013, saat=21, richtung=(0, 1, -.3))
    s.haare(26, .010, .9, .00024, saat=22, richtung=(0, 1, 0), wo=lambda p, n, c: step(.018, .025, p[:, 1]))
    return s


# ------------------------------------------------------------------ Hinterleib
def hinterleib(art, dehnung=0.0):
    """5 Rückenplatten, die sich dachziegelartig überlappen; der Rand jeder Platte ist dünn und heller."""
    s = Netz()
    if art == "k":
        z0, z1, W, O, U = .092, -.132, .0720, .0590, .0520
    elif art == "a":
        z0, z1, W, O, U = .082, -.078, .0500, .0440, .0400
    else:
        z0, z1, W, O, U = .070, -.082, .0370, .0340, .0310
    L = z0 - z1
    nr, ns = 520, 220
    t = np.linspace(0, 1, nr)
    t = .5 - .5 * np.cos(np.pi * t)
    form = np.sin(np.pi * t ** .85) ** (.55 if art == "k" else .62)                          # glattes Ei: Stützpunkte ergaben im Gegenlicht einen eckigen Umriss
    kanten = [.335, .555, .735, .870]
    a = np.linspace(0, 2 * np.pi, ns, endpoint=False)
    A, T = np.meshgrid(a, t)
    F = np.repeat(form[:, None], ns, 1)
    ca, sa = np.cos(A), np.sin(A)
    hoch = .0021 if art == "k" else .0006              # Königin ist im Film groß im Bild: Platten müssen wirklich übereinander liegen
    rand = np.zeros_like(T); stufe = np.zeros_like(T)
    for i, k in enumerate(kanten):
        kk = k + .010 * np.cos(2 * A) + .014 * np.minimum(sa, 0) + .0014 * np.sin(A * 9 + i) - .0008 * np.sin(A * 23)
        u = T - kk
        stufe += (np.where(u < 0, 1, 0) * hoch * np.exp(u / .045) - np.where(u >= 0, 1, 0) * hoch * 1.3 * np.exp(-u / .030)) * W / .072
        fl = .62 + .38 * np.sin(A * 3 + 2.1 * i) * np.sin(A * 5.3 + i) + .20 * np.sin(A * 17 + 3 * i)          # heller Hautsaum vor der Kante, dahinter sofort die dunkle nächste Platte; rundum ungleich breit und hell
        rand = np.maximum(rand, np.where(u < 0, np.exp(u / (.0065 + .0035 * np.sin(A * 4 + i))), np.exp(-u / .0014) * .5) * np.clip(fl, .15, 1) if art == "k" else np.where(u < 0, np.exp(u / .0048), np.exp(-u / .0050) * .85))
    e = 2.12
    sp = lambda v: np.sign(v) * np.abs(v) ** (2 / e)
    X = W * F * sp(ca)
    Y = np.where(sa > 0, O, U) * F * sp(sa)
    # vorne senkrechter Abfall mit Mulde für die Schuppe, Rücken gewölbt, Spitze nach unten
    Z = z0 - L * T
    Z = Z - .012 * np.clip(1 - T / .10, 0, 1) ** 2 * step(.35, -.6, sa) * F
    # Kante zwischen Rücken- und Bauchplatten
    naht = np.exp(-((sa + .42) / .035) ** 2) * step(.05, .2, T) * step(.97, .85, T)
    r = np.sqrt((X / W) ** 2 + (Y / O) ** 2) + 1e-6
    nx, ny = X / W / r, Y / O / r
    hub = (stufe * step(0, .1, F) - .0016 * naht)
    X = X + nx * hub * step(0, .15, F); Y = Y + ny * hub * step(0, .15, F)
    Y = Y - .020 * (T - .45) ** 2 * step(.45, 1, T) * (W / .072) + .004 * np.sin(T * np.pi)
    v = np.stack([X, Y, Z], -1)
    # Normalen aus dem Gitter
    du = np.gradient(v, axis=0); dv = np.roll(v, -1, 1) - np.roll(v, 1, 1)
    n = np.cross(dv, du); ln = np.linalg.norm(n, axis=-1, keepdims=True)
    n = np.where(ln > 1e-14, n / np.maximum(ln, 1e-14), 0)
    n[0] = [0, 0, 1]; n[-1] = [0, 0, -1]
    if (n[nr // 2] * (v[nr // 2] * [1, 1, 0])).sum() < 0:
        n[1:-1] = -n[1:-1]
    i, k = np.meshgrid(np.arange(nr - 1), np.arange(ns), indexing="ij")
    p, q = i * ns + k, i * ns + (k + 1) % ns
    f = np.concatenate([np.stack([p, q, q + ns], -1).reshape(-1, 3), np.stack([p, q + ns, p + ns], -1).reshape(-1, 3)])
    vv, nn = v.reshape(-1, 3), n.reshape(-1, 3)
    x = np.cross(vv[f[:, 1]] - vv[f[:, 0]], vv[f[:, 2]] - vv[f[:, 0]])
    if (x * nn[f[:, 0]]).sum() < 0:
        f = f[:, ::-1]
    mk = np.zeros((nr, ns, 4), np.float32)
    mk[..., 0] = np.clip(rand * .95 + naht * .5, 0, 1) * step(0, .1, F)
    s.add(vv, nn, f, mk.reshape(-1, 4))
    s.fertig()
    glatt = lambda p, n, c: np.where(c[:, 0] > .55, .1, 1)
    s.haare({"k": 19000, "a": 8000, "m": 4500}[art], .0070, .13, .000125, wo=glatt, saat=31, streu=.28)      # dichter anliegender Flaum: bricht den Glanz seidig auf, sonst wirkt der Hinterleib wie Metall
    s.haare({"k": 760, "a": 210, "m": 90}[art], .0135, .85, .00026, wo=lambda p, n, c: np.where(c[:, 0] > .25, 1, .22) * np.where(p[:, 1] > -.02, 1, .5), saat=32, biegen=.6)
    s.haare(46, .0085, .5, .00023, wo=lambda p, n, c: step(z1 + .010, z1 + .003, p[:, 2]), saat=33)
    return s


# ------------------------------------------------------------------ Beine und Fühler (Länge 1 entlang +z, Dicke = Radius 1 wird in szene.py skaliert)
def schenkel(verh):
    """verh = Länge / Dicke des Teils"""
    s = Netz(); t = np.linspace(0, 1, 90)
    r = prof(t, [(0, .30), (.03, .46), (.10, .62), (.26, .96), (.42, 1.02), (.66, .78), (.86, .50), (.95, .46), (.985, .42), (1, .24)])
    c = np.stack([0 * t, .55 * np.sin(np.pi * t) * .5, t * verh], 1)
    ton = prof(t, [(0, 1), (.10, .80), (.25, .42), (.70, .45), (.88, .80), (1, 1)])                      # Mitte dunkel, Gelenke hell
    s.rohr(c, np.stack([r * .66, r], 1), 32, np.stack([.12 * (ton > .9), 0 * t, 0 * t, ton], 1))
    _knopf(s, (0, 0, verh), .42)
    s.fertig()
    s.haare(620, .42, .22, .009, saat=41, richtung=(0, 0, 1))
    s.haare(26, 1.0, .9, .016, saat=42, richtung=(0, 0, 1))
    return s


def _knopf(s, c, r, m=(.30, 0, 0, 1)):
    c = np.array(c, float)
    s.feld(c - r * 1.4, c + r * 1.4, r * .13, lambda P: np.linalg.norm(P - c, axis=-1) - r, m)


def schiene(verh):
    s = Netz(); t = np.linspace(0, 1, 90)
    r = prof(t, [(0, .30), (.03, .44), (.08, .37), (.28, .52), (.55, .64), (.82, .66), (.95, .60), (1, .34)])
    c = np.stack([0 * t, .5 * np.sin(np.pi * t) * .45, t * verh], 1)
    ton = prof(t, [(0, 1), (.10, .85), (.30, .62), (.75, .66), (.92, .92), (1, 1)])
    s.rohr(c, np.stack([r * .74, r], 1), 28, np.stack([0 * t, 0 * t, 0 * t, ton], 1))
    for x in (-.18, .22):                       # Sporn
        u = np.linspace(0, 1, 12)
        s.rohr(np.stack([x + .25 * x * u, -.35 - .55 * u, verh * .985 + 1.7 * u], 1), .11 * (1 - u) + .01, 8, BEIN)
    s.fertig()
    s.haare(750, .50, .32, .010, saat=43, richtung=(0, 0, 1))
    s.haare(40, .95, .75, .017, saat=44, richtung=(0, 0, 1), wo=lambda p, n, c: step(0, -.3, p[:, 1]))
    return s


def fuss(verh):
    """5 Glieder, leicht durchhängend, Krallen und Haftlappen"""
    s = Netz()
    gl = [0, .46, .63, .76, .86, 1.0]
    for i in range(5):
        a, b = gl[i] * verh, gl[i + 1] * verh
        u = np.linspace(0, 1, 26)
        r0 = [.44, .40, .38, .36, .33][i]
        r = r0 * prof(u, [(0, .58), (.08, .76), (.5, .84), (.84, 1.0), (.95, .92), (1, .62)])
        z = a + (b - a) * u
        y = -.9 * np.sin(np.pi * np.clip(z / verh, 0, 1)) * .30
        s.rohr(np.stack([0 * u, y, z], 1), r, 18, (.12, 0, 0, 1))
    u = np.linspace(0, 1, 16)
    for sd in (-1, 1):
        C = np.stack([sd * (.12 + .55 * np.sin(u * 1.5)), .12 * np.sin(u * 2.6) - .55 * u ** 2, verh + 1.15 * u - .5 * u ** 2], 1)
        s.rohr(C, .15 * (1 - u) ** .7 + .012, 8, (0, 0, 0, .8))
    s.feld((-.4, -.35, verh - .2), (.4, .2, verh + .7), .035, lambda P: ell(P, (0, -.08, verh + .25), (.22, .13, .32)), (.8, 0, 0, 1))
    s.fertig()
    s.haare(520, .50, .45, .011, saat=45, richtung=(0, 0, 1))
    s.haare(60, .8, .65, .016, saat=46, richtung=(0, 0, 1), wo=lambda p, n, c: step(0, -.25, p[:, 1]))
    return s


def schaft(verh):
    s = Netz(); t = np.linspace(0, 1, 80)
    r = prof(t, [(0, .55), (.015, .62), (.035, .50), (.055, .34), (.09, .40), (.30, .50), (.65, .60), (.92, .68), (.98, .60), (1, .3)])
    c = np.stack([0 * t, -.6 * np.sin(np.pi * t) ** 1 * .6, t * verh], 1)
    s.rohr(c, r, 24, BEIN)
    s.fertig()
    s.haare(600, .42, .26, .010, saat=47, richtung=(0, 0, 1))
    s.haare(14, .9, .9, .015, saat=48, richtung=(0, 0, 1))
    return s


def geissel(verh):
    """11 Glieder, Spitze dicker; leicht gebogen"""
    s = Netz()
    lg = np.array([1.55, 1.0, .95, .95, .97, 1.0, 1.02, 1.05, 1.08, 1.12, 1.85]); z = np.concatenate([[0], np.cumsum(lg)]) / lg.sum()
    for i in range(11):
        u = np.linspace(0, 1, 22)
        r0 = .40 + .20 * (i / 10) ** .8
        r = r0 * (prof(u, [(0, .62), (.08, .84), (.40, .95), (.80, 1.0), (.94, .92), (1, .66)]) if i < 10 else prof(u, [(0, .62), (.08, .84), (.40, 1.0), (.70, .88), (.92, .48), (1, .03)]))
        zz = z[i] + (z[i + 1] - z[i]) * u
        s.rohr(np.stack([0 * u, 1.1 * np.sin(np.pi * zz) * .8, zz * verh], 1), r, 20, (.10, 0, 0, 1))
    s.fertig()
    s.haare(3200, .24, .42, .0075, saat=49, richtung=(0, 0, 1))
    return s


# ------------------------------------------------------------------ Flügel
def fluegel():
    """Vorder- und Hinterflügel einer Seite, Gelenk im Ursprung, Länge 1 nach -z, Vorderrand +x; Punkte als (Länge, quer).
    Geäder nach Makrofotos von Lasius niger: kräftiges dunkles Band am Vorderrand, Randfleck, kleine sechseckige Zelle in der Mitte,
    große geschlossene Zelle an der Spitze, nach außen auslaufende Längsadern. Adern: (Punkte, Dicke Anfang, Dicke Ende, Dunkelheit)."""
    V = [(0, 0), (.10, .035), (.30, .058), (.52, .066), (.72, .068), (.86, .056), (.95, .020), (1.0, -.045), (.985, -.115), (.93, -.180), (.80, -.235), (.62, -.255), (.45, -.225), (.28, -.150), (.12, -.060), (0, -.012)]
    H = [(0, -.02), (.12, -.045), (.30, -.085), (.48, -.120), (.62, -.150), (.70, -.195), (.69, -.250), (.60, -.300), (.46, -.310), (.32, -.265), (.18, -.170), (.06, -.070), (0, -.035)]
    AV = [([(0, 0), (.10, .034), (.30, .056), (.52, .063)], .0062, .0048, .9), ([(0, -.004), (.12, .017), (.32, .043), (.52, .055)], .0070, .0052, 1.0),
          ([(.52, .062), (.62, .063), (.74, .063), (.86, .053), (.93, .030)], .0044, .0024, .55),
          ([(.02, -.008), (.14, -.012), (.27, -.022), (.385, -.040)], .0052, .0040, .55),
          ([(.30, .042), (.345, .018), (.40, .000)], .0040, .0036, .4), ([(.40, .000), (.385, -.040)], .0036, .0036, .3), ([(.385, -.040), (.425, -.074)], .0036, .0036, .3),
          ([(.425, -.074), (.480, -.064)], .0034, .0034, .3), ([(.480, -.064), (.500, -.024)], .0034, .0034, .3), ([(.500, -.024), (.455, .004)], .0034, .0034, .3), ([(.455, .004), (.40, .000)], .0036, .0036, .3),
          ([(.500, -.024), (.560, -.022), (.625, -.004)], .0036, .0036, .35), ([(.605, .050), (.612, .022), (.625, -.004)], .0042, .0036, .45),
          ([(.625, -.004), (.72, .006), (.81, .028), (.885, .050)], .0038, .0030, .4), ([(.625, -.004), (.72, -.034), (.83, -.066), (.95, -.090)], .0034, .0008, .2),
          ([(.425, -.074), (.52, -.112), (.63, -.150), (.76, -.186)], .0034, .0008, .2), ([(.425, -.074), (.50, -.135), (.555, -.200)], .0028, .0006, .15),
          ([(.01, -.012), (.12, -.042), (.25, -.086), (.40, -.140), (.50, -.184)], .0050, .0016, .6), ([(.235, -.020), (.250, -.086)], .0034, .0034, .35)]
    AH = [([(0, -.024), (.14, -.054), (.33, -.096), (.45, -.119)], .0046, .0028, .55), ([(.02, -.028), (.15, -.074), (.30, -.122), (.40, -.152)], .0036, .0030, .35), ([(.33, -.096), (.40, -.152)], .0028, .0026, .25),
          ([(.40, -.152), (.50, -.186), (.62, -.222)], .0028, .0006, .2), ([(.40, -.152), (.45, -.215), (.50, -.275)], .0024, .0005, .15), ([(.33, -.096), (.46, -.140), (.62, -.175)], .0026, .0007, .2), ([(.04, -.036), (.17, -.110), (.28, -.190)], .0026, .0006, .25)]
    return dict(V=np.array(V), H=np.array(H), AV=AV, AH=AH, stigma=np.array([(.515, .056), (.545, .046), (.58, .044), (.612, .050), (.640, .0615), (.60, .0650), (.55, .0650)]))


FBILD = (3072, 1312, 1.04, -.345, .44)            # Bildgröße, Länge, unterer Rand quer, Breite quer


def fluegel_bild(k):
    """Bild eines Flügels (0 vorn, 1 hinten): R Ader, G Dunkelheit der Ader, B Höhe des Reliefs (Adern erhaben, Haut dazwischen gewellt)"""
    import cv2
    from scipy.interpolate import splprep, splev
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, "fluegel%d_%d.png" % (k, int(os.path.getmtime(__file__))))
    if os.path.exists(p):
        return p
    D = fluegel(); W, Hh, LG, Q0, QB = FBILD; ss = W / LG
    px = lambda q: np.stack([q[:, 0] * ss, (Q0 + QB - q[:, 1]) * Hh / QB], 1)
    a, d = np.zeros((Hh, W), np.float32), np.zeros((Hh, W), np.float32)
    r = np.random.default_rng(31 + k)
    for q, w0, w1, dk in D["AV" if k == 0 else "AH"]:
        q = np.array(q, float); L = np.linalg.norm(np.diff(q, axis=0), axis=1).sum()
        if len(q) > 2:
            tk, _ = splprep(q.T, s=0, k=min(3, len(q) - 1)); q = np.array(splev(np.linspace(0, 1, 400), tk)).T
        else:
            q = q[0] + (q[1] - q[0]) * np.linspace(0, 1, 200)[:, None]
        n = len(q); u = np.linspace(0, 1, n); q = q + .0004 * np.stack([np.sin(u * L * 70 + r.uniform(0, 6)), np.sin(u * L * 55 + r.uniform(0, 6))], 1) * (np.sin(np.pi * u) ** .5)[:, None]
        m = np.zeros((Hh, W), np.float32); P = px(q)
        ds = np.maximum(.80 * (w0 + (w1 - w0) * u), .0011) * ss * (1 + .08 * np.sin(u * L * 60 + r.uniform(0, 6)))      # echte Adern sind 15 bis 50 µm breit
        for i in range(n - 1):
            cv2.line(m, tuple(np.round(P[i] * 16).astype(int).tolist()), tuple(np.round(P[i + 1] * 16).astype(int).tolist()), 1.0, max(1, int(round(ds[i]))), cv2.LINE_AA, 4)
        m = m * 1.0
        if w1 < .001:                             # läuft in der Haut aus
            for i0 in range(0, n - 1, 8):
                pass
            fern = np.linalg.norm(np.stack(np.meshgrid(np.arange(W), np.arange(Hh)), -1) - P[0], axis=-1) / np.linalg.norm(P[-1] - P[0])
            m = m * np.clip(1.35 - fern, .25, 1)
        a = np.maximum(a, m); d = np.maximum(d, m * dk)
    if k == 0:
        st = D["stigma"]; tk, _ = splprep(np.vstack([st, st[:1]]).T, s=0, per=True); q = np.array(splev(np.linspace(0, 1, 120), tk)).T
        m = np.zeros((Hh, W), np.float32); cv2.fillPoly(m, [np.round(px(q) * 16).astype(np.int32)], .92, cv2.LINE_AA, 4)
        a = np.maximum(a, m); d = np.maximum(d, m * .62)
    # Saum: die Haut endet in einer feinen verdickten Kante, erst dadurch liest man den Umriss
    st = np.vstack([D["V" if k == 0 else "H"]] * 2)[:len(D["V" if k == 0 else "H"]) + 1]; tk, _ = splprep(st.T, s=0, per=True); q = np.array(splev(np.linspace(0, 1, 900), tk)).T
    m = np.zeros((Hh, W), np.float32); cv2.polylines(m, [np.round(px(q) * 16).astype(np.int32)], True, .55, 11, cv2.LINE_AA, 4)
    a = np.maximum(a, m); d = np.maximum(d, m * .35)
    # zum Gelenk hin wird der ganze Flügel derb und braun
    wz = np.clip(1 - np.arange(W) / ss / .07, 0, 1)[None]
    a = np.maximum(a, wz * .55); d = np.maximum(d, wz * .5)
    a = cv2.GaussianBlur(a, (0, 0), 1.6); hof = cv2.GaussianBlur(a, (0, 0), 9)
    w = r.normal(size=(Hh // 16, W // 64)).astype(np.float32); w = cv2.GaussianBlur(cv2.resize(w, (W, Hh), interpolation=cv2.INTER_CUBIC), (0, 0), 12); w = w / w.std()
    fern = cv2.distanceTransform((a < .4).astype(np.uint8), cv2.DIST_L2, 5) / ss
    hoehe = .30 + .24 * a + .10 * hof + .05 * w * np.clip(fern / .02, 0, 1) + .22 * np.clip(fern / .04, 0, 1) ** .5 * np.sin(cv2.GaussianBlur(fern, (0, 0), 8) * 160) * .35
    a = np.clip(a + .06 * np.clip(hof - .02, 0, 1) * (1 - a), 0, 1)                     # bräunlicher Hof neben den Adern
    cv2.imwrite(p, (np.clip(np.stack([hoehe, d / np.maximum(a, .05), a], -1), 0, 1) * 65535).astype(np.uint16))
    return p


TEILE = {"KopfK": lambda: kopf("k"), "KopfA": lambda: kopf("a"), "KopfM": lambda: kopf("m"), "Kiefer": kiefer, "BrustK": lambda: brust("k"), "BrustA": lambda: brust("a"),
         "BrustM": lambda: brust("m"), "Stiel": stiel, "LeibK": lambda: hinterleib("k"), "LeibA": lambda: hinterleib("a"), "LeibM": lambda: hinterleib("m"),
         "Schenkel": lambda: schenkel(9.0), "Schiene": lambda: schiene(9.5), "Fuss": lambda: fuss(13.0), "Schaft": lambda: schaft(11.0), "Geissel": lambda: geissel(11.0)}


def _bauen(name):
    teil(name)


def teil(name):
    """v, n, f, c, Haare [(k, 5, 3)], Haardicke [(k, 5)]"""
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, "%s_%d_%d.npz" % (name, VERSION, int(os.path.getmtime(__file__))))
    if not os.path.exists(p):
        s = TEILE[name]()
        np.savez(p, v=s.v, n=s.n, f=s.f, c=s.c, h=np.concatenate([k for k, _ in s.haar]), w=np.concatenate([w for _, w in s.haar]))
    return np.load(p)


if __name__ == "__main__":
    import sys
    import time
    from multiprocessing import Pool
    t0 = time.time()
    with Pool(3) as p:
        for n, _ in zip(TEILE, p.imap(_bauen, TEILE)):
            pass
    for n in TEILE:
        q = teil(n)
        print(n, len(q["v"]), len(q["f"]), len(q["h"]), q["v"].min(0).round(3), q["v"].max(0).round(3))
    print("%.0f s" % (time.time() - t0))
