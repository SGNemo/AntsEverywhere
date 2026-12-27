# -*- coding: utf-8 -*-
"""Macht aus den Film-Ameisen (Tools/IntroLab/kino/ameise.py, Teile als npz) spieltaugliche Formen mit wenig Dreiecken.

    pip install numpy scipy fast-simplification
    python3 Tools/AntForm/backen.py ORDNER_MIT_NPZ
    python3 Tools/AntForm/backen.py --scan          (nur Kopf und Kiefer aus dem Mikro-CT-Scan, Tools/IntroLab/kino/scan/, nach AntFormenScan.inl)

Schreibt Private/Ants/Core/AntFormen.inl (Formen als Text, gelesen von AntMeshKit.cpp). Je Teil eine nahe Form (0) und eine
grobe (1) für die ganze Ameise in mittlerer Entfernung. Achsen: x Seite, y oben, z vorne, cm bei Größe 1. Stab-Teile (Beine, Fühler,
Kiefer) werden auf Länge 1 entlang +z gebracht, ihre Dicke passt zu den Stabdicken in AntPose (AP_Rod).
Maske: R Gelenkhaut/Plattenrand (an Stab-Teilen: Helligkeit, 0 schwarzbraune Mitte … 1 gelbbraunes Gelenk), G Auge, B Haar,
A Beine/Fühler/Kiefer. KopfA, Kiefer und die Stab-Teile kommen aus Tools/IntroLab/kino/nah.py (Steam-Bilder), die Brust der
Arbeiterin aus dem Scan (brust()), der Rest aus ameise.py; einfach alle npz in einen Ordner legen, bei gleichem Namen gilt die neueste.
"""
import base64
import glob
import os
import sys

import fast_simplification
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial import cKDTree

HIER = os.path.dirname(os.path.abspath(__file__))
ZIEL = os.path.join(HIER, "../../Unreal/AntsEverywhere/Source/AntsEverywhere/Private/Ants/Core/AntFormen.inl")

# Name im Spiel: (Film-Teil, Dreiecke nah, Dreiecke grob, Länge des Films, Dicke Film / Dicke AP_Rod, Borsten nah, Flaum-Härchen nah)
D = .0100                                           # Beindicke der Arbeiterin im Film
TEILE = {
    "Head":          ("KopfA", 6000, 420, None, None, 150, 420),
    "Mesosoma":      ("BrustA", 7800, 420, None, None, 90, 800),
    "Petiole":       ("Stiel", 1500, 90, None, None, 22, 60),
    "Gaster":        ("LeibA", 4400, 420, None, None, 999, 3600),
    "QueenHead":     ("KopfK", 6400, 0, None, None, 200, 420),
    "QueenMesosoma": ("BrustK", 6400, 0, None, None, 200, 600),
    "QueenGaster":   ("LeibK", 5600, 0, None, None, 330, 1000),
    "Femur":         ("Schenkel", 420, 40, 9.0, D / .016, 26, 110),
    "Tibia":         ("Schiene", 420, 30, 9.5, D * .82 / .011, 34, 110),
    "Tarsus":        ("Fuss", 380, 30, 13.0, D * .62 / .011, 18, 24),
    "Scape":         ("Schaft", 420, 30, 11.0, D * .60 / .010, 12, 90),
    "Funiculus":     ("Geissel", 1150, 40, 11.0, D * .72 / .011, 0, 100),
    "Mandible":      ("Kiefer", 640, 24, None, None, 24, 0),
}


SCAN = {      # Kopf und Kiefer aus dem Scan, stehen im Spiel neben den alten Formen (Schalter ant.scan)
    "HeadScan":      ("KopfA", 8600, 0, None, None, 1000, 900),
    "MandibleScanR": ("KieferA", 1700, 0, None, None, 22, 0),
}


def scan_teil(film):
    """Teil aus Tools/IntroLab/kino/scan.py ohne die angeklebten Erdkrümel"""
    sys.path.insert(0, os.path.join(HIER, "../IntroLab/kino")); os.environ["AE_SCAN"] = "1"
    import ameise
    import nah  # noqa: F401  hängt die Scan-Teile ein
    s = ameise.TEILE[film](); v, n, f, c = (np.array(x) for x in (s.v, s.n, s.f, s.c))
    if film == "KopfA":
        f = f[c[f[:, 0], 3] < .5]; da, f = np.unique(f, return_inverse=True); v, n, c, f = v[da], n[da], c[da], f.reshape(-1, 3); c[:, 2] = 0; c[:, 3] = 0      # Blau heißt im Scan Grubenhaut, im Spiel wäre es Auge
    else:
        c = np.tile([.42, 0, 0, 1.], (len(v), 1)); rl = .20 * (v[:, 2] - .306) + .5 * np.clip(v[:, 2] - .66, 0, 1); c[:, 0] = .36 - .36 * np.clip((-.44 - v[:, 0] - rl) * 9, 0, 1)      # Zähne dunkler
    if film == "KieferA":                           # Endzahn etwas kürzer, sonst steht er im Spiel als schwarzer Haken zur Seite
        v = v.astype(np.float64); u = np.clip((-.55 - v[:, 0]) / .2, 0, 1) ** 2 * np.clip((v[:, 2] - .77) / .03, 0, 1); my = v[(v[:, 0] < -.66) & (v[:, 2] > .8), 1].mean()
        v[:, 0] += .015 * u; v[:, 2] += .02 * u; v[:, 1] += (my - v[:, 1]) * .6 * u
        a, b = v[:, 0], v[:, 2]; M = np.stack([1 + 0 * a, a, b, a * a, a * b, b * b], 1); y = M @ np.linalg.lstsq(M, v[:, 1], rcond=None)[0]     # im Spiel sieht man sie meist flach von vorn: weniger gewölbt
        v[:, 1] = y + (v[:, 1] - y) * .72; v[:, 1] -= .45 * (y - y[np.argmin(a * a + (b - .1) ** 2)])
        from scipy.sparse import coo_matrix, diags                                                   # Fläche glätten, Zahnrand und Spitze behalten: echte Kiefer sind feste Platten
        k = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]); A = coo_matrix((np.ones(len(k)), (k[:, 0], k[:, 1])), shape=(len(v),) * 2).tocsr(); A = A + A.T
        A = diags(1 / np.maximum(np.asarray(A.sum(1)).ravel(), 1)) @ A; rl = .20 * (b - .306) + .5 * np.clip(b - .66, 0, 1); m = (np.clip((a + .40 + rl) / .10, 0, 1) * np.clip((.74 - b) / .08, 0, 1))[:, None]
        for _ in range(160):
            v = v + m * (A @ v - v)
        n = eckennormalen(v, f)
    h, w = np.concatenate([k for k, _ in s.haar]), np.concatenate([w for _, w in s.haar])
    if film == "KopfA":
        v0 = v.astype(np.float64); v = ohne_hals(v0); v = spielkopf(v, f); h = h.astype(np.float64); h += (v - v0)[cKDTree(v0).query(h[:, 0])[1]][:, None];     # Härchen gehen mit der Haut mit
        n = eckennormalen(v, f); h, w = mehr_borsten(v, n, h, w)
        t = [taster(v, sd, *a) for sd in (-1, 1) for a in ((.034, .0085, .034, .0010), (.030, .0040, .019, .0009))] + [gelenk(v, n, sd) for sd in (-1, 1)]
    return dict(v=v, n=n, f=f, c=c, h=h, w=w, **(dict(dazu=t) if film == "KopfA" else {}))


def ohne_hals(v):
    """Der Scan endet hinten unten mit dem Stumpf des Halses. Im Spiel sitzt der Hals woanders, dort wäre er ein Knubbel: Abstand von der Kopfmitte glatt überbrücken."""
    R = np.linalg.norm(v, axis=1); d = v / R[:, None]; k = np.array([0, -.70, -.714]); w = np.degrees(np.arccos(np.clip(d @ k, -1, 1)))
    a, b = d[:, 0], d @ np.array([0, .714, -.70]); M = np.stack([1 + 0 * a, a * a, b, b * b, a * a * b], 1); ring = (w > 27) & (w < 42) & (R > .025)
    q = np.linalg.lstsq(M[ring], R[ring], rcond=None)[0]; m = np.clip((31 - w) / 5, 0, 1)
    return d * (R + m * (np.minimum(M @ q, .047) - R))[:, None]


def spielkopf(v, f):
    """Falten an Fühlergruben und Kopfschild glätten (das grobe Netz macht daraus Knicke), Wangen und Kehle nach vorn etwas verjüngen"""
    from scipy.sparse import coo_matrix, diags
    k = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]); A = coo_matrix((np.ones(len(k)), (k[:, 0], k[:, 1])), shape=(len(v),) * 2).tocsr(); A = A + A.T
    A = diags(1 / np.maximum(np.asarray(A.sum(1)).ravel(), 1)) @ A; x, y, z = v.T
    m = np.clip((y - .002) / .004, 0, 1) * np.clip((z + .004) / .006, 0, 1) * np.clip((.0335 - np.abs(x)) / .004, 0, 1) * np.clip((.0535 - z) / .004, 0, 1); m = m[:, None]
    for _ in range(22):
        v = v + m * (A @ v - v)
    v = kopfschild(v, f, A)
    # Mundhöhle unter den Kiefern füllen: ihre Gruben sahen im Spiel von vorn unten wie ein eingedrücktes Gesicht aus
    x, y, z = v.T; m = np.clip((.004 - y) / .006, 0, 1) * np.clip((z - .010) / .010, 0, 1); R = np.linalg.norm(v, axis=1); d = v / R[:, None]; R0 = R.copy()
    for _ in range(1500):
        R = np.maximum(R, R + m * (A @ R - R))
    for _ in range(250):
        R = R + m * (A @ R - R)
    v = d * np.minimum(R, R0 + .012)[:, None]
    # Fühlergrube: flache runde Mulde mit weichem Rand, darin sitzt der Gelenkkopf des Schafts
    nn = eckennormalen(v, f)
    for sd in (-1, 1):
        o = np.flatnonzero((v[:, 1] > .010) & (np.hypot(v[:, 0] - sd * .0197, v[:, 2] - .0122) < .0008)); r = np.linalg.norm(v - v[o].mean(0), axis=1)
        v = v - nn * (.0021 * np.exp(-(r / .0040) ** 2) - .0003 * np.exp(-((r - .0075) / .0025) ** 2))[:, None]
    x, y, z = v.T; y = y * (1 - .13 * np.clip(-y / .012, 0, 1) * np.clip((z + .030) / .025, 0, 1))      # Kehle flacher, sonst wirkt der Kopf von der Seite aufgebläht
    t = np.clip((z - .002) / .05, 0, 1); t = t * t * (3 - 2 * t); u = np.clip((.004 - y) / .012, 0, 1)
    return mund(np.stack([x * (1 - .26 * t * u), y * (1 - .50 * t * u), z], 1), A)


def mund(v, A):
    """Vorderrand des Kopfschilds: die Delle über den Kiefern sah im Spiel wie ein zweiter Mund aus. Jetzt läuft die Platte leicht gewölbt bis
    über den Kieferansatz. Darunter weicht das Kinn nach hinten, sonst steht unter den Kiefern eine flache dunkle Wand."""
    x, y, z = v.T; oben, unten = .0115, -.0030; vorn = z > .040; b = cKDTree(np.stack([x, y], 1)[vorn]); zv = z[vorn]
    rand = lambda a, h: np.mean(np.sort(zv[b.query(np.stack([a, np.full(len(a), h)], 1), k=12)[1]], 1)[:, 6:], 1)
    nah = vorn & (np.abs(x) < .021) & (y > unten - .004) & (y < oben); a = np.abs(x[nah]); t = np.clip((y[nah] - unten) / (oben - unten), 0, 1)
    zo, zu = (rand(a, oben) + rand(-a, oben)) / 2, (rand(a, unten) + rand(-a, unten)) / 2
    soll = zu + (zo - zu) * t + .0016 * np.sin(np.pi * t); m = np.clip((.021 - a) / .006, 0, 1) * np.clip((y[nah] - unten + .003) / .002, 0, 1)
    z = z.copy(); z[nah] += m * np.maximum(soll - z[nah], 0)
    k = np.clip((-.0065 - y) / .009, 0, 1) * np.clip((z - .020) / .030, 0, 1); z = z - .0135 * k ** 1.3
    v = np.stack([x, y, z], 1); w = (np.clip((z - .032) / .008, 0, 1) * np.clip((.013 - y) / .003, 0, 1) * np.clip((.026 - np.abs(x)) / .005, 0, 1))[:, None]
    for _ in range(6):
        v = v + .6 * w * (A @ v - v)
    return v


def kopfschild(v, f, A):
    """Kopfschild (Clypeus) wie auf Makrofotos: gewölbte Platte mit flachem Kiel, ringsum eine Naht, dazwischen die kleine Stirnplatte"""
    x, y, z = v.T; oben = np.clip((y - .002) / .005, 0, 1); n = eckennormalen(v, f); a = np.abs(x)
    halb = np.interp(z, [.0165, .020, .030, .042, .052], [.0050, .0080, .0125, .0180, .0205])     # halbe Breite der Platte, nach vorn breiter
    d = np.minimum(halb - a, z - .0165)                                                             # Abstand vom Rand, innen positiv
    t = np.clip(d / .0110, 0, 1); woelb = .0021 * np.sin(t * np.pi / 2) * np.clip((.0545 - z) / .010, 0, 1) ** .5
    kiel = .0006 * np.exp(-(x / .0022) ** 2) * np.clip((z - .020) / .008, 0, 1) * np.clip((.052 - z) / .008, 0, 1)
    naht = -.0008 * np.exp(-(d / .0011) ** 2) * np.clip((.050 - z) / .006, 0, 1) * np.clip((z - .0165) / .006, .3, 1)
    v = v + n * (oben * (woelb + kiel + naht))[:, None]
    for sd in (-1, 1):                              # Wange greift um den Kieferansatz, sonst liegt der Kiefer im Spiel wie ein Riegel vor dem Kopf
        g = v - [sd * .0245, -.0060, .0365]; v = v + (np.exp(-(g[:, 0] / .0052) ** 2 - (g[:, 1] / .0085) ** 2 - (g[:, 2] / .0120) ** 2) * .0062)[:, None] * norm(np.array([sd * .30, .0, 1.]))
    for _ in range(4):
        v = v + .5 * oben[:, None] * (A @ v - v)
    return v


def mehr_borsten(v, n, h, w):
    """Borsten des Films für das Spiel etwas länger und dicker, dazu einzelne an Wangen, Hinterkopf und Kehle: von der Seite zeigt der Umriss sonst keine"""
    b = w[:, 0] > .00016; h = h.astype(np.float64); w = w.astype(np.float64); h[b] = h[b, :1] + (h[b] - h[b, :1]) * 1.05; w[b] *= .95
    z = np.random.default_rng(5); i = z.permutation(np.flatnonzero((v[:, 2] < .040) & (np.abs(v[:, 2] - .002) + np.abs(v[:, 1]) > .012) & ~((np.abs(v[:, 0]) > .030) & (np.abs(v[:, 2] + .001) < .017) & (v[:, 1] > -.006)) & (np.linalg.norm(v, axis=1) > .028)))[:84]
    r = norm(n[i] + [0, 0, .25] + z.normal(0, .22, (84, 3))); L = z.uniform(.006, .0105, 84)[:, None, None]; s = np.linspace(0, 1, 5)[None, :, None]
    neu = v[i][:, None] + L * (s * r[:, None] + .22 * s * s * np.array([0, 0, 1.]))
    vorn = np.flatnonzero(v[:, 1] > .004); baum = cKDTree(v[vorn][:, [0, 2]]); x = np.linspace(-.0175, .0175, 10) + z.normal(0, .0011, 10)      # Borstenreihe am Vorderrand des Kopfschilds, ragt über die Kiefer
    zv = np.array([v[vorn][np.abs(v[vorn, 0] - a) < .0012, 2].max() for a in x]) - z.uniform(.0010, .0075, 10); o = v[vorn[baum.query(np.stack([x, zv], 1))[1]]]
    r = norm(np.stack([x * 9, z.uniform(.12, .45, 10), np.ones(10)], 1) + z.normal(0, .16, (10, 3))); L = z.uniform(.007, .016, 10)[:, None, None]
    rand = o[:, None] + L * (s * r[:, None] - 1.0 * s * s * np.array([0, 1., 0]))
    return np.concatenate([h, neu, rand]), np.concatenate([w, np.tile(w[b][:1], (84, 1)), np.tile(np.maximum(w[b][:1] * .8, .000162), (10, 1))])


def gelenk(v, n, sd, r=.0027):
    """heller Gelenkkopf des Fühlerschafts, sitzt zur Hälfte in der Grube"""
    o = np.flatnonzero((v[:, 1] > .010) & (np.hypot(v[:, 0] - sd * .0197, v[:, 2] - .0118) < .0008)); b = np.linspace(0, np.pi, 7); a = np.arange(14) * 2 * np.pi / 14
    N = np.stack([np.outer(np.sin(b), np.cos(a)), np.outer(np.cos(b), np.ones(14)), np.outer(np.sin(b), np.sin(a))], -1).reshape(-1, 3)
    i = np.arange(84); j = i // 14 * 14 + (i + 1) % 14; f = np.concatenate([np.stack([i, j, j + 14], 1)[14:], np.stack([i, j + 14, i + 14], 1)[:70]]); P = v[o].mean(0) + norm(n[o].mean(0)) * r * -.30 + N * r
    g = np.cross(P[f[:, 1]] - P[f[:, 0]], P[f[:, 2]] - P[f[:, 0]]); return P, N, (.56, 0, 0, 1), f if (g * N[f].mean(1)).sum() > 0 else f[:, ::-1]


def taster(v, sd, z0, x0, L, r, ringe=11, seiten=8):
    """Taster unter dem Kopf (wie ameise.py), entlang der Kehle des Scans"""
    t = np.linspace(0, 1, ringe); x, z = sd * (x0 + .004 * t), z0 - L * t; b = cKDTree(v[v[:, 1] < -.008][:, [0, 2]]); vb = v[v[:, 1] < -.008, 1]
    y = np.array([vb[b.query([a, min(e, .027)], k=40)[1]].min() for a, e in zip(x, z)]) - .0006 - .0042 * np.sin(np.clip(t * 1.25, 0, 1) * np.pi) ** .7
    C = np.stack([x, y, z], 1); T = norm(np.gradient(C, axis=0)); A = norm(np.cross(T, [1., 0, 0])); B = np.cross(T, A); w = np.arange(seiten) * 2 * np.pi / seiten
    N = A[:, None] * np.cos(w)[None, :, None] + B[:, None] * np.sin(w)[None, :, None]; R = r * (.8 + .3 * (np.arange(ringe) % 2)) * np.where(t > .99, .25, np.where(t > .89, .8, 1))
    i = np.arange((ringe - 1) * seiten); j = i // seiten * seiten + (i + 1) % seiten; f = np.concatenate([np.stack([i, j, j + seiten], 1), np.stack([i, j + seiten, i + seiten], 1)])
    P = (C[:, None] + N * R[:, None, None]).reshape(-1, 3); N = N.reshape(-1, 3); g = np.cross(P[f[:, 1]] - P[f[:, 0]], P[f[:, 2]] - P[f[:, 0]])
    return P, N, (.30, 0, 0, 1), f if (g * N[f[:, 0]]).sum() > 0 else f[:, ::-1]


def kappe(mitte, halb, hell, ringe=7, seiten=12):
    """runder Abschluss für ein offenes Rohrende"""
    b, a = np.linspace(0, np.pi, ringe), np.arange(seiten) * 2 * np.pi / seiten; N = np.stack([np.outer(np.sin(b), np.cos(a)), np.outer(np.sin(b), np.sin(a)), np.outer(np.cos(b), np.ones(seiten))], -1).reshape(-1, 3); P = np.array(mitte) + N * halb
    i = np.arange((ringe - 1) * seiten); j = i // seiten * seiten + (i + 1) % seiten; f = np.concatenate([np.stack([i, j, j + seiten], 1)[seiten:], np.stack([i, j + seiten, i + seiten], 1)[:-seiten]]); g = np.cross(P[f[:, 1]] - P[f[:, 0]], P[f[:, 2]] - P[f[:, 0]])
    return P, norm(N / np.array(halb)), (hell, 0, 0, 1), f if (g * N[f].mean(1)).sum() > 0 else f[:, ::-1]


def norm(v):
    return v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-20)


def eckennormalen(v, f):
    x = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    n = np.zeros_like(v)
    for k in range(3):
        np.add.at(n, f[:, k], x)
    return norm(n)


def verschweissen(v, f, *attr):
    """gleiche Punkte zusammenlegen, sonst reißt das Vereinfachen die Naht auf"""
    _, i, inv = np.unique(np.round(v / (np.ptp(v, axis=0).max() * 1e-6)).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    f = inv.reshape(-1)[f]
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])]
    return (v[i], f, *[a[i] for a in attr])


def vereinfachen(q, zahl):
    da, f = np.unique(q["f"], return_inverse=True)  # nur benutzte Punkte, sonst kommen Farbe und Normale von weggelassenen Flächen
    v, f, n, c = verschweissen(q["v"][da].astype(np.float64), f.reshape(-1, 3), q["n"][da], q["c"][da])
    x = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    if (x * n[f[:, 0]]).sum() < 0:
        f = f[:, ::-1]
    m = 1.0 / np.ptp(v, axis=0).max()               # das Werkzeug rechnet in Einfachgenauigkeit
    w, g = (v * m).astype(np.float32), f.astype(np.int32)
    for agg in (2, 4, 6, 8, 10):
        if len(g) > zahl * 1.03:
            w, g = fast_simplification.simplify(w, g, target_count=zahl, agg=agg)
    w = w / m
    g = g.astype(np.int64)
    benutzt = np.unique(g)
    neu = np.full(len(w), -1); neu[benutzt] = np.arange(len(benutzt))
    w, g = w[benutzt], neu[g]
    en = eckennormalen(w, g)
    # Normale und Maske vom feinen Netz, aber nur von Punkten, die in die gleiche Richtung zeigen
    _, i = cKDTree(v).query(w, k=12)
    passt = (n[i] * en[:, None]).sum(-1)
    k = np.argmax(passt > .5, axis=1)
    j = i[np.arange(len(w)), k]
    gut = passt.max(1) > .5
    nn = np.where(gut[:, None], norm(n[j]), en)
    return w, nn, g, c[j].astype(np.float64)


# Dicke der Beinglieder (Lage, Halbmesser) nach Fotos und Scan: Schenkel eine schlanke Spindel mit kleinem Schenkelring am Ansatz, Schiene fast
# ein gleichmäßiger Stab, der zum Fuß hin zuläuft. Vorher waren beide Keulen mit einer Kugel als Knie
BEIN = {"Schenkel": [(0, .33), (.35, .45), (.66, .46), (.90, .24), (1.35, .40), (2.2, .58), (3.3, .69), (4.5, .66), (6, .53), (7.5, .44), (8.5, .38), (9.0, .31), (9.4, .28)],
        "Schiene": [(0, .31), (.5, .27), (1, .26), (3, .35), (6, .47), (8.3, .50), (9.0, .41), (9.4, .32), (9.6, .28)]}


def schlank(q, ziel):
    """Halbmesser eines Beinglieds auf die Zielwerte bringen, Haut und Härchen gemeinsam"""
    v = q["v"].astype(np.float64); b = np.linspace(v[:, 2].min(), v[:, 2].max(), 46); m = (b[1:] + b[:-1]) / 2; k = np.clip(np.digitize(v[:, 2], b) - 1, 0, 44); da = [i for i in range(45) if (k == i).sum() > 8]
    lo, hi = (np.array([fn(v[k == i][:, :2], axis=0) for i in da]) for fn in (np.min, np.max)); r = np.maximum((hi - lo).mean(1) / 2, .34 if ziel is BEIN["Schenkel"] else .25); mi = (lo + hi) / 2
    for a in "vh":
        x = q[a].astype(np.float64); z = x[..., 2]; f = np.interp(z, *np.array(ziel).T) / np.interp(z, m[da], r); c = np.stack([np.interp(z, m[da], mi[:, j]) for j in (0, 1)], -1)
        if a == "h":                                # Härchen behalten ihre Länge, nur der Fuß geht mit der Haut mit
            x[..., :2] += ((x[:, :1, :2] - c[:, :1]) * (f[:, :1, None] - 1))
        else:
            x[..., :2] = c + (x[..., :2] - c) * f[..., None]
        q[a] = x


def fussrohr(q, zahl, seiten=8):
    """Fußglieder als ein durchgehendes Rohr mit Einschnürungen; nur die Krallen kommen aus dem Film-Netz (beim Vereinfachen rissen die Glieder auseinander)"""
    v = q["v"].astype(np.float64); fugen = [5.83, 8.45, 9.80, 10.95]; z = np.array(sorted([0, 1.4, 2.8, 4.4] + [j + d for j in fugen for d in (-.45, -.10, .04, .40)] + [7.0, 11.75])); mi, r = [], []
    for x in z:
        p = v[np.abs(v[:, 2] - x) < .22][:, :2]; mi.append((p.min(0) + p.max(0)) / 2); r.append(np.ptp(p, axis=0).mean() / 2)
    mi, r = np.array(mi), np.minimum(np.array(r), .33) * .92; r[[i for i, x in enumerate(z) if any(abs(x - j - .04) < .01 for j in fugen)]] *= .84
    a = np.arange(seiten) * 2 * np.pi / seiten; kr = np.stack([np.cos(a), np.sin(a)], 1); n = len(z); P = np.concatenate([(mi[:, None] + r[:, None, None] * kr).reshape(-1, 2), np.repeat(z, seiten)[:, None]], 1)
    i = np.arange((n - 1) * seiten); j = i // seiten * seiten + (i + 1) % seiten; f = np.concatenate([np.stack([i, j, j + seiten], 1), np.stack([i, j + seiten, i + seiten], 1)])
    w, nn, g, c = vereinfachen(dict(q, f=q["f"][(v[q["f"]][..., 2] > 11.4).all(1)]), zahl); C = np.zeros((len(P), 4)); C[:, 0], C[:, 3] = q["c"][:, 0].mean(), 1
    return np.concatenate([P, w]), np.concatenate([np.tile(np.concatenate([kr, 0 * kr[:, :1]], 1), (n, 1)), nn]), np.concatenate([f, g + len(P)]), np.concatenate([C, c])


def geissel(q, seiten=11, lang=11.0):
    """Geißel: ein durchgehendes Rohr mit 11 Gliedern, die nur an schmalen Furchen eingeschnürt sind. Das Vereinfachen des Film-Netzes riss die
    Glieder zu einzelnen Tonnen auseinander. Mittellinie aus dem Film, Dicke und Gliedlängen wie geissel() in nah.py."""
    v = q["v"].astype(np.float64)
    lg = np.array([1.55, 1.0, .95, .95, .97, 1.0, 1.02, 1.05, 1.08, 1.12, 1.85]); g = np.concatenate([[0], np.cumsum(lg)]) / lg.sum()
    t, r, hell = [], [], []
    for i in range(11):
        r0 = .35 + .24 * (i / 10) ** .8
        profil = [(0, .85), (.07, .975), (.45, 1.0), (.95, .985)] if i < 10 else [(0, .945), (.06, .985), (.40, 1.0), (.68, .88), (.88, .58), (1, .06)]
        for u, k in profil:
            t.append(g[i] + (g[i + 1] - g[i]) * u); r.append(r0 * k * (.75 if i == 0 and u == 0 else 1)); hell.append(.54)
    t, r = np.array(t), np.array(r); z = t * lang; n = len(z)
    b = np.linspace(0, lang, 45); m = (b[1:] + b[:-1]) / 2; k = np.clip(np.digitize(v[:, 2], b) - 1, 0, 43); da = np.unique(k)
    mi = np.stack([np.interp(z, m[da], [(v[k == i, a].min() + v[k == i, a].max()) / 2 for i in da]) for a in (0, 1)], 1)
    mi = np.stack([np.polyval(np.polyfit(z, mi[:, a], 5), z) for a in (0, 1)], 1)
    a = np.arange(seiten) * 2 * np.pi / seiten; kr = np.stack([np.cos(a), np.sin(a)], 1)
    P = np.concatenate([(mi[:, None] + r[:, None, None] * kr).reshape(-1, 2), np.repeat(z, seiten)[:, None]], 1)
    steig = np.repeat(np.clip(np.gradient(r, z), -3, 3) * np.where(z < .93 * lang, .20, 1), seiten)      # Furchen nur schwach schattiert, sonst wirkt die Geißel gebändert
    N = norm(np.concatenate([np.tile(kr, (n, 1)), -steig[:, None]], 1))
    f = [q for i in range(n - 1) for j in range(seiten) for o, l in [(i * seiten, (j + 1) % seiten)]
         for q in ((o + j, o + l, o + seiten + l), (o + j, o + seiten + l, o + seiten + j))]
    C = np.zeros((len(P), 4)); C[:, 0], C[:, 3] = np.repeat(hell, seiten), 1
    return P, N, np.array(f), C


SAUM = .046                                         # Breite des hellen Plattenrands (Anteil der Länge)
PLATTE = .0026                                      # Höhe der Stufe am Hinterrand einer Platte, cm
KANTEN = [.285, .495, .690, .850]                   # Plattenränder wie hinterleib() im Film


def platten(q, nr=520, ns=220):
    """Hinterleib der Arbeiterin aus Platten, die sich dachziegelartig überlappen: jede wölbt sich etwas, steigt zum Hinterrand an und fällt dort als
    Stufe auf die nächste ab. Das Relief aus dem Film sah im Spiel nach eingeritzten Rillen in einem Ei aus."""
    V, N = (q[k][:nr * ns].reshape(nr, ns, 3).astype(np.float64) for k in "vn"); g = lambda X, s: gaussian_filter1d(X, s, axis=0, mode="nearest"); e = np.clip(np.minimum(np.arange(nr), nr - 1 - np.arange(nr)) / 40, 0, 1)[:, None, None]
    V = V + (g(V, 16) - V) * e; dz = np.gradient(V, axis=0); N = norm(np.cross(np.roll(V, -1, 1) - np.roll(V, 1, 1), dz)); N = norm(N * np.sign((N * (V - V.mean(1, keepdims=True))).sum(-1, keepdims=True) + 1e-9)); N[:4], N[-4:] = [0, 0, 1.], [0, 0, -1.]
    t = (.5 - .5 * np.cos(np.pi * np.arange(nr) / (nr - 1)))[:, None]; w = np.arange(ns) / ns * 2 * np.pi; K = np.stack([0 * w] + kanten(w) + [0 * w + 1]); off, steig = np.zeros((nr, ns)), np.zeros((nr, ns)); s = np.linalg.norm(dz, axis=-1)
    for i in range(5):
        a, b = K[i], K[i + 1]; u = (t - a) / (b - a); m = (u >= 0) & (u < 1); h = PLATTE * (1 if i < 4 else 0)
        off = np.where(m, h * u ** 1.6 + .0009 * np.sin(np.pi * np.clip(u, 0, 1)), off)
    for i in range(5):                              # Steigung nur innerhalb der Platte, damit die Normale an der Stufe nicht verschmiert
        a, b = K[i], K[i + 1]; u = np.clip((t - a) / (b - a), 0, 1); m = (t >= a) & (t < b); h = PLATTE * (1 if i < 4 else 0); du = np.gradient(t[:, 0])[:, None] / (b - a)
        steig = np.where(m, (h * 1.6 * u ** .6 + .0009 * np.pi * np.cos(np.pi * u)) * du / np.maximum(s, 1e-6), steig)
    T = norm(dz + 1e-12); V = V + N * off[..., None] * e; N = norm(N - T * steig[..., None] * e); v, n = q["v"].astype(np.float64).copy(), q["n"].astype(np.float64).copy(); v[:nr * ns], n[:nr * ns] = V.reshape(-1, 3), N.reshape(-1, 3)
    c = q["c"].astype(np.float64).copy(); c[:nr * ns, 0] = 0
    return dict(q, v=v, n=n, c=c)


def kanten(w):
    return [k + .010 * np.cos(2 * w) + .014 * np.minimum(np.sin(w), 0) + .0014 * np.sin(w * 9 + i) - .0008 * np.sin(w * 23) for i, k in enumerate(KANTEN)]


def gitter(q, ringe, spalten, nr=520, ns=220, glatt=.72):
    """Hinterleib: der Film hat ihn als Gitter (Ringe längs, Spalten rundum). Neue Ringe laufen genau an den gewellten Plattenrändern
    entlang, damit die Ränder auch mit wenig Dreiecken scharf bleiben."""
    V, N, C = (q[k][:nr * ns].reshape(nr, ns, -1).astype(np.float64) for k in "vnc")
    if ringe > 20:                                  # Platten liegen flacher aufeinander: halbe Stufenhöhe, sonst ist der Umriss gezackt
        V = V + glatt * (gaussian_filter1d(V, 16, axis=0, mode="nearest") - V) * np.clip(np.minimum(np.arange(nr), nr - 1 - np.arange(nr)) / 40, 0, 1)[:, None, None]
    A = np.arange(spalten) * (ns / spalten); w = A / ns * 2 * np.pi
    kk = kanten(w)
    rand = [-SAUM, -.012, -.0030, -.0004, .0004, .0060] if ringe > 20 else []
    basis = .5 - .5 * np.cos(np.pi * np.linspace(.03, .985, ringe))
    alle = sorted([t for t in basis if not rand or not any(-SAUM - .002 < t - k < .016 for k in KANTEN)] + [k + r for k in KANTEN for r in rand])
    st = np.array([0.0] + KANTEN + [1.0]); ver = np.stack([0 * w] + [a - k for a, k in zip(kk, KANTEN)] + [0 * w])
    T = np.array([t + np.array([np.interp(t, st, ver[:, j]) for j in range(spalten)]) for t in alle])
    I = np.arccos(1 - 2 * np.clip(T, 0, 1)) / np.pi * (nr - 1)
    i0 = np.clip(I.astype(int), 0, nr - 2); fr = (I - i0)[..., None]
    j0 = A.astype(int) % ns; fj = (A - A.astype(int))[None, :, None]

    def lies(X):
        a = X[i0, j0] * (1 - fr) + X[i0 + 1, j0] * fr
        b_ = X[i0, (j0 + 1) % ns] * (1 - fr) + X[i0 + 1, (j0 + 1) % ns] * fr
        return (a * (1 - fj) + b_ * fj).reshape(-1, X.shape[-1])
    v, n, c = lies(V), norm(lies(N)), lies(C)
    if rand:                                        # heller, dünner Hinterrand jeder Platte: läuft weich aus, statt nur ein Strich zu sein
        saum = np.array([max([0.0] + [1 - (k - t) / SAUM for k in KANTEN if -1e-9 < k - t < SAUM]) for t in alle])
        c[:, 0] = np.maximum(c[:, 0], np.repeat(saum, spalten))
    a, b = len(alle), spalten
    x, y = np.meshgrid(np.arange(a - 1), np.arange(b), indexing="ij")
    p, z = (x * b + y).ravel(), (x * b + (y + 1) % b).ravel()
    v = np.concatenate([v, V[0].mean(0)[None], V[-1].mean(0)[None]]); n = np.concatenate([n, [[0, 0, 1.0]], [[0, 0, -1.0]]]); c = np.concatenate([c, [c[0]], [c[-1]]])
    f = np.concatenate([np.stack([p, z, z + b], -1), np.stack([p, z + b, p + b], -1)] + [[[a * b + e, r * b + j, r * b + (j + 1) % b] for j in range(b)] for e, r in ((0, 0), (1, a - 1))])
    k = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    um = (k * n[f].sum(1)).sum(1) < 0
    f[um] = f[um][:, ::-1]
    return v, n, f, c


def stange(q, ringe, seiten, lang):
    """grober Stab: Röhre um die Mittellinie des Film-Teils"""
    v, c = q["v"].astype(np.float64), q["c"].astype(np.float64)
    z = np.linspace(0, lang, ringe); h = lang / (ringe - 1) * .5
    mitte, rad, hell = np.zeros((ringe, 2)), np.zeros(ringe), np.zeros(ringe)
    for i, x in enumerate(z):
        m = np.abs(v[:, 2] - x) < max(h * .35, lang * .02)
        p = v[m][:, :2] if m.any() else np.zeros((1, 2))
        lo, hi = np.percentile(p, 5, axis=0), np.percentile(p, 95, axis=0)
        mitte[i] = (lo + hi) / 2; rad[i] = max((hi - lo).mean() / 2, .12); hell[i] = c[m][:, 0].mean() if m.any() else 0
    a = np.arange(seiten) * 2 * np.pi / seiten; k = np.stack([np.cos(a), np.sin(a)], 1)
    P = np.concatenate([(mitte[:, None] + rad[:, None, None] * k).reshape(-1, 2), np.repeat(z, seiten)[:, None]], 1)
    n = np.tile(np.concatenate([k, 0 * k[:, :1]], 1), (ringe, 1))
    f = []
    for i in range(ringe - 1):
        for j in range(seiten):
            l = (j + 1) % seiten; o = i * seiten
            f += [(o + j, o + l, o + seiten + l), (o + j, o + seiten + l, o + seiten + j)]
    C = np.zeros((len(P), 4)); C[:, 0], C[:, 3] = np.repeat(hell, seiten), 1
    return P, n, np.array(f), C


class Form:
    def __init__(s):
        s.v, s.n, s.c, s.f, s.z = [], [], [], [], 0

    def add(s, v, n, c, f):
        s.v.append(v); s.n.append(n); s.c.append(np.broadcast_to(c, (len(v), 4))); s.f.append(np.asarray(f) + s.z); s.z += len(v)

    def alles(s):
        return np.concatenate(s.v), np.concatenate(s.n), np.concatenate(s.c), np.concatenate(s.f)


def haare(form, q, borstenzahl, flaum, stab, saat):
    """abstehende Borsten als dreiseitige Spitzen (9 Dreiecke), anliegender Flaum als einzelne schmale Dreiecke"""
    h, w = q["h"].astype(np.float64), q["w"].astype(np.float64)
    if not len(h):
        return
    grenze = np.median(w[:, 0]) * 1.15              # Köpfe seit Steam-Fassung 8: Flaum in vier Dicken bis .00014, Borsten ab .00018
    if w[:, 0].min() < .000085:
        grenze = .00016
    borste = w[:, 0] > grenze if stab != "kiefer" else np.ones(len(h), bool)
    HAAR = (0, 0, 1, 0)
    borsten = np.flatnonzero(borste)
    borsten = np.random.default_rng(saat + 100).permutation(borsten)[:borstenzahl] if borstenzahl < 1000 else borsten
    zufall = np.random.default_rng(saat + 7)
    for p, d in zip(h[borsten], w[borsten]):
        if stab is False:                           # jede Borste anders lang, dünner und etwas gebogen, sonst sieht es nach eingesteckten Stoppeln aus
            L = np.linalg.norm(p[4] - p[0]); p = p[0] + (p - p[0]) * (zufall.uniform(.50, 1.30) if zufall.random() > .10 else .28); p = p + (np.linspace(0, 1, 5)[:, None] ** 2) * zufall.normal(0, .13, 3) * L; d = d * .72
        r0, r1, sp = p[0], p[2], p[4]
        t = norm(r1 - r0); a = norm(np.cross(t, [.31, .77, .55])); b = np.cross(t, a)
        e = [a * np.cos(k * 2.0944) + b * np.sin(k * 2.0944) for k in range(3)]
        v = np.array([r0 + x * d[0] * 1.15 for x in e] + [r1 + x * d[0] * .85 for x in e] + [sp])
        n = np.array(e + e + [t])
        f = []
        for k in range(3):
            l = (k + 1) % 3
            f += [(k, l, 3 + l), (k, 3 + l, 3 + k), (3 + k, 3 + l, 6)]
        form.add(v, n, HAAR, f)
    rest = np.flatnonzero(~borste)
    rest = np.random.default_rng(saat).permutation(rest)[:flaum]
    if len(rest):
        baum = cKDTree(q["v"]); _, i = baum.query(h[rest, 0]); nn = norm(q["n"][i].astype(np.float64))
        for p, d, n in zip(h[rest], w[rest], nn):
            t = p[4] - p[0]; s = norm(np.cross(n, t)) * d[0] * 1.7
            v = np.array([p[1] * .5 + p[0] * .5 - s, p[1] * .5 + p[0] * .5 + s, p[4]])
            nz = np.cross(v[1] - v[0], v[2] - v[0])
            f = [(0, 1, 2)] if nz @ n > 0 else [(0, 2, 1)]
            if stab:
                f.append(f[0][::-1])                # an Beinen sieht man den Flaum auch von der Seite
            form.add(v, np.array([n, n, n]), HAAR, f)


def oktaeder(n):
    n = np.nan_to_num(n, nan=0.0); n = np.where(np.abs(n).sum(-1, keepdims=True) < 1e-6, [0.0, 1.0, 0.0], n)
    n = n / np.abs(n).sum(-1, keepdims=True)
    x, y, z = n.T
    u, w = np.where(z < 0, (1 - np.abs(y)) * np.where(x >= 0, 1, -1), x), np.where(z < 0, (1 - np.abs(x)) * np.where(y >= 0, 1, -1), y)
    return np.clip(np.round((np.stack([u, w], -1) * .5 + .5) * 255), 0, 255).astype(np.uint8)


HUEFTE = (((.0120, -.0030, .0440), (.0240, -.0270, .0270), .0150), ((.0110, -.0020, .0110), (.0270, -.0245, .0000), .0128), ((.0105, -.0010, -.0170), (.0270, -.0205, -.0340), .0135))      # Hüften vorn, Mitte, hinten: Wurzel, Spitze (= coxa in AntPose.cpp), Dicke


def brust(ringe=260, spalten=176, hr=36, hs=26):
    """Brust der Arbeiterin nach dem Scan (BrustA.npz): Buckel, Naht und Mulde wie am echten Tier. Der Scan hat die Hüften in der Lage des toten
    Tiers, darum kommt nur der Rumpf aus dem Scan (beide Seiten gemittelt, gegen die Hüften jeweils die schmalere) und die Hüften gleichmäßig dazu."""
    d = np.load(os.path.join(HIER, "../IntroLab/kino/scan/BrustA.npz")); v = d["v"].astype(np.float64); w = np.arange(spalten) * 2 * np.pi / spalten      # 0 = oben
    zz = np.linspace(-.047, .0712, 240); halb = np.linspace(0, np.pi, spalten // 2 + 1); R = np.zeros((240, len(halb))); ym = np.zeros(240)
    for i, z in enumerate(zz):
        q = v[np.abs(v[:, 2] - z) < .0009]; oben = q[np.abs(q[:, 0]) < .003, 1].max(); yk = -.006; ym[i] = max(.45 * oben + .55 * yk, yk + .001)
        seite = []
        for sd in (-1, 1):
            a = q[(q[:, 0] * sd > -.001) & (q[:, 1] > yk)]; ph = np.arctan2(a[:, 0] * sd, a[:, 1] - ym[i]); r = np.hypot(a[:, 0], a[:, 1] - ym[i]); b = np.clip(np.round(ph / np.pi * (len(halb) - 1)), 0, len(halb) - 1).astype(int)
            k = np.array([r[b == j].max() if (b == j).any() else np.nan for j in range(len(halb))]); g = np.isfinite(k); seite.append(np.interp(halb, halb[g], k[g]) if g.sum() > 4 else np.full(len(halb), .002))
        s = np.minimum(*seite); tief = np.clip((halb - 1.75) / .5, 0, 1); unten = (ym[i] + .0155) if z < .045 else (ym[i] + .0155) * max(.2, 1 - (z - .045) / .034)
        breit = s[np.argmin(np.abs(halb - 1.75))]; e = 1 / np.sqrt((np.sin(halb) / breit) ** 2 + (np.cos(halb) / max(unten, .002)) ** 2); R[i] = s * (1 - tief) + np.minimum(e, breit * 1.1) * tief
    e0 = np.argmin(np.abs(zz + .0315)); k = np.clip((zz[e0] - zz[:e0]) / .0155, 0, 1); R[:e0] = R[e0] * (1 - .16 * k[:, None] * np.cos(np.clip(halb, 0, np.pi / 2)) - .20 * k[:, None]); ym[:e0] = ym[e0] - .0075 * k      # dahinter liegen im Scan Hüften und Stielchen an: Abfall nach hinten frei fortgesetzt
    ym = gaussian_filter1d(ym, 5); R = gaussian_filter1d(gaussian_filter1d(R, 1.6, axis=0, mode="nearest"), 1.4, axis=1, mode="mirror")
    k = np.linspace(0, 1, ringe); z = np.interp(.5 - .5 * np.cos(np.pi * k), [0, 1], [-.0512, .0700]); rr = np.array([np.interp(z, zz, R[:, j]) for j in range(len(halb))]).T; yy = np.interp(z, zz, ym)
    zu = np.sqrt(np.clip(1 - np.clip((-.034 - z) / .0172, 0, 1) ** 2.6, 0, 1)); vz = np.sqrt(np.clip(1 - np.clip((z - .055) / .0150, 0, 1) ** 3, 0, 1)); yy = yy * zu - .001 * (1 - zu)
    z8 = z[:, None]; h = halb[None]
    naht = lambda z0, tiefe, b: tiefe * np.exp(-((z8 - z0) / b) ** 2) * np.clip(1.9 - h, 0, 1)
    rr = rr - .0011 * np.exp(-((z8 - .0285) / .0035) ** 2) * np.sin(np.clip(h, 0, 2.2)) ** 2 - naht(.0300 - .012 * np.sin(np.clip(halb, 0, 1.6)) ** 2, .0021, .0011) - naht(.0135 + .001 * np.cos(2 * halb), .0027, .0018) - .0036 * np.exp(-((z8 - .0040 - .011 * (h - 1.6)) / .0009) ** 2) * np.clip((h - 1.05) / .2, 0, 1) - .0032 * np.exp(-((h - 1.62 + 6 * (z8 - .02)) / .040) ** 2) * np.clip((z8 - .012) / .004, 0, 1) * np.clip((.036 - z8) / .004, 0, 1)      # Naht hinter dem Vorderrücken, Mulde vor dem letzten Abschnitt
    rr = rr + .0016 * np.exp(-((z8 - .0128) / .0016) ** 2 - ((h - .55) / .09) ** 2) + .0010 * np.exp(-((z8 + .020) / .0016) ** 2 - ((h - 1.35) / .09) ** 2) - .0005 * np.exp(-((z8 + .020) / .0006) ** 2 - ((h - 1.35) / .035) ** 2)      # Atemlöcher
    z = z + .11 * np.maximum(z - .022, 0)            # Vorderrücken bis unter den Kopf gezogen, sonst klafft dort eine Lücke
    rr = rr * (1 - .10 * np.exp(-((z8 - .0135) / .0085) ** 2) * np.sin(np.clip(h, 0, 2.2)) ** 2 + .07 * np.exp(-((z8 + .014) / .012) ** 2) * np.sin(np.clip(h, 0, 2.2)) ** 2)      # Taille vor dem letzten Abschnitt deutlicher: im Spiel sieht man sie sonst von oben nicht
    rr = rr * (zu * np.maximum(vz, .02))[:, None]; j = np.minimum(np.arange(spalten), spalten - np.arange(spalten)); rr = np.maximum(rr[:, j], 1e-5)
    V = np.stack([rr * np.sin(w), yy[:, None] + rr * np.cos(w), np.repeat(z[:, None], spalten, 1)], -1).reshape(-1, 3)
    i = np.arange((ringe - 1) * spalten); n1 = i // spalten * spalten + (i + 1) % spalten; F = np.concatenate([np.stack([i, i + spalten, n1], 1), np.stack([n1, i + spalten, n1 + spalten], 1)])
    C = np.zeros((len(V), 4)); C[:, 0] = np.repeat(.16 * np.exp(-((z - .0135) / .0022) ** 2), spalten)
    for o, u, r in HUEFTE:
        for sd in (-1, 1):
            a, b = np.array(o) * [sd, 1, 1], np.array(u) * [sd, 1, 1]; m, nr = hs, hr; s = np.linspace(0, 1, nr); T = b - a; T /= np.linalg.norm(T); q1 = norm(np.cross(T, [0, 0, 1.])); q2 = np.cross(T, q1)
            pr = r * np.interp(s, [0, .1, .30, .58, .76, .83, .91, .97, 1], [.66, .94, .84, .58, .40, .31, .37, .26, .04]); ph = np.arange(m) * 2 * np.pi / m
            P = a + (b - a) * s[:, None] + .0022 * np.sin(np.pi * s)[:, None] * np.array([sd, 0, 0]); X = (P[:, None] + pr[:, None, None] * (q1 * np.cos(ph)[:, None] + .70 * q2 * np.sin(ph)[:, None])).reshape(-1, 3)
            e = np.arange((nr - 1) * m); e1 = e // m * m + (e + 1) % m; f = np.concatenate([np.stack([e, e1, e + m], 1), np.stack([e1, e1 + m, e + m], 1)]); F = np.concatenate([F, f + len(V)])
            c = np.zeros((len(X), 4)); c[:, 0] = np.repeat(.55 * np.clip((s - .80) / .06, 0, 1), m); V, C = np.concatenate([V, X]), np.concatenate([C, c])
    N = eckennormalen(V, F); teil = np.concatenate([np.zeros(ringe * spalten, int), 1 + np.arange(6).repeat(hr * hs)])
    for k in range(7):
        m = teil == k; mitte = V[m].mean(0)
        if (N[m] * (V[m] - mitte)).sum() < 0:
            g = m[F[:, 0]]; F[g] = F[g][:, ::-1]
    return dict(v=V, n=eckennormalen(V, F), f=F, c=C)


def brusthaare(q, saat=5):
    """kurzer anliegender Flaum und wenige stehende Borsten auf dem Rücken, wie auf den Fotos"""
    z = np.random.default_rng(saat); v, n = q["v"], q["n"]; w = np.zeros(len(v)); np.add.at(w, q["f"].ravel(), np.repeat(np.linalg.norm(np.cross(v[q["f"][:, 1]] - v[q["f"][:, 0]], v[q["f"][:, 2]] - v[q["f"][:, 0]]), axis=1), 3))
    H, W = [], []
    for zahl, lo, hi, d, steil, wo in ((1100, .0022, .0060, .00012, .30, n[:, 1] > -.3), (90, .0075, .0130, .00024, 1.0, (n[:, 1] > .55) & (v[:, 1] > .012))):
        p = w * wo; i = z.choice(len(v), zahl, p=p / p.sum(), replace=False); r = n[i] * steil + [0, 0, -.8 if steil < .5 else -.25] + z.normal(0, .16, (zahl, 3)); r = norm(r - n[i] * np.minimum((r * n[i]).sum(1) - .22, 0)[:, None])
        L = z.uniform(lo, hi, zahl)[:, None, None]; s = np.linspace(0, 1, 5)[None, :, None]; H.append(v[i][:, None] + L * (s * r[:, None] + .20 * s * s * np.array([0, 0, -1.]))); W.append(np.full((zahl, 1), d))
    return np.concatenate(H), np.concatenate(W)


def leibhaare(q, nr=520, ns=220, saat=6):
    """Hinterleib der Arbeiterin: dichter anliegender Flaum nach hinten, dazu Borsten in Querreihen vor jedem Plattenrand (wie auf den Fotos) statt wirr verteilt"""
    z = np.random.default_rng(saat); V, N = (q[k][:nr * ns].reshape(nr, ns, 3).astype(np.float64) for k in "vn"); zeile = lambda t: np.clip(np.arccos(1 - 2 * np.clip(t, .01, .985)) / np.pi * (nr - 1), 1, nr - 2).astype(int)
    t = [z.uniform(.02, .97, 4600)]; s = [z.integers(0, ns, 4600)]; reihe = [(k - .020, 34) for k in KANTEN] + [(.14, 18), (.24, 24), (.45, 24), (.65, 24), (.80, 20), (.93, 18)]
    for k, m in reihe:
        w = (np.arange(m) + z.uniform(-.38, .38, m)) / m; t.append(k + z.normal(0, .006, m)); s.append((w * ns).astype(int) % ns)
    t, s = np.concatenate(t), np.concatenate(s); fl = np.arange(len(t)) < 4600; w = s / ns * 2 * np.pi      # in Büscheln mit dünneren Stellen, am Bauch und in der Plattenmitte weniger: gleichmäßig gesät sieht nach Bürste aus
    bu = .5 + .27 * np.sin(t * 23 + 2.3 * np.sin(w * 2 + 1)) + .23 * np.sin(w * 5 + 9 * t + 2); da = z.random(len(t)) < np.where(fl, .05 + 1.25 * bu, 2.0 * bu - .30); t, s, fl = t[da], s[da], fl[da]; i = zeile(t); p, n = V[i, s], N[i, s]
    r = n * np.where(fl, .20, .85)[:, None] + [0, 0, -.9] + z.normal(0, 1, (len(t), 3)) * np.where(fl, .20, .20)[:, None]; r = norm(r - n * np.minimum((r * n).sum(1) - np.where(fl, .12, .45), 0)[:, None])
    L = np.where(fl, z.uniform(.0018, .0062, len(t)), z.uniform(.0055, .0165, len(t)))[:, None, None]; u = np.linspace(0, 1, 5)[None, :, None]
    return p[:, None] + L * (u * r[:, None] + .16 * u * u * np.array([0, 0, -1.])), np.where(fl, .000095, .00022)[:, None]


def schuppe(ringe=110, spalten=72, saat=8):
    """Stielchen: kurzer runder Stiel, darauf quer eine aufrechte Schuppe wie bei Lasius: unten dick, oben eine schmale runde Kante, von vorn
    ein breites Oval mit flachem Scheitel. Die Breite wird im Spiel mit 0,56 malgenommen (AntPose.cpp)."""
    z0 = .0012; u = np.linspace(-1, 1, ringe); z = z0 + .0195 * np.sign(u) * np.abs(u) ** 1.9; d = z - z0
    p = np.exp(-np.abs(d / np.where(d > 0, .0050, .0042)) ** 2.4)      # vorn gewölbt, hinten steiler, Scheitel rund
    zu = np.sqrt(np.clip(1 - np.clip((np.abs(d) - .0165) / .0031, 0, 1) ** 2, .0004, 1)); w = np.arange(spalten) * 2 * np.pi / spalten; c, s = np.cos(w), np.sin(w)      # 0 = oben
    form = np.clip(p, 0, 1); hoch = .0052 + .0205 * form; tief = .0050 + .0010 * form; breit = .0092 + .0148 * form ** .8; mitte = -.0060
    e = (np.abs(s) ** 2.3 + np.abs(c) ** 2.3) ** (-1 / 2.3)      # leicht eckiges Oval: Scheitel flach, Schultern rund
    x = breit[:, None] * s * e * (1 - .18 * np.clip(-c, 0, 1)); y = mitte + np.where(c > 0, hoch[:, None], tief[:, None]) * c * e; y = y - .0012 * form[:, None] ** 3 * np.exp(-(x / .006) ** 2) * (c > 0)
    zz = z[:, None] + .0022 * form[:, None] * np.clip((y - mitte) / .027, 0, 1)      # Scheitel ein wenig nach vorn geneigt
    V = np.stack([x * zu[:, None], mitte + (y - mitte) * zu[:, None], zz], -1).reshape(-1, 3)
    i = np.arange((ringe - 1) * spalten); n1 = i // spalten * spalten + (i + 1) % spalten; F = np.concatenate([np.stack([i, i + spalten, n1], 1), np.stack([n1, i + spalten, n1 + spalten], 1)]); N = eckennormalen(V, F)
    if (N * (V - V.mean(0))).sum() < 0:
        F = F[:, ::-1]; N = -N
    r = np.random.default_rng(saat); H, W = [], []; oben = np.flatnonzero(V[:, 1] > .0135); alle = np.flatnonzero(np.abs(V[:, 2] - z0) < .015)
    for zahl, wo, lo, hi, dick, steil in ((22, oben, .0065, .0110, .00020, 1.), (60, alle, .0022, .0045, .00010, .35)):
        j = r.choice(wo, zahl, replace=False); a = norm(N[j] * steil + [0, .55, -.25] + r.normal(0, .16, (zahl, 3))); a = norm(a - N[j] * np.minimum((a * N[j]).sum(1) - .25, 0)[:, None])
        L = r.uniform(lo, hi, zahl)[:, None, None]; t = np.linspace(0, 1, 5)[None, :, None]; H.append(V[j][:, None] + L * (t * a[:, None] + .16 * t * t * np.array([0, 0, -1.]))); W.append(np.full((zahl, 1), dick) * np.array([[1, .9, .75, .5, 0]]))
    return dict(v=V, n=N, f=F, c=np.zeros((len(V), 4)), h=np.concatenate(H), w=np.concatenate(W))


def main(ordner):
    teile, daten = [], bytearray(); scan = ordner == "--scan"; vor = "AFS" if scan else "AF"; ziel = ZIEL.replace(".inl", "Scan.inl") if scan else ZIEL
    for name, (film, nah, grob, lang, dicke, borsten, flaum) in (SCAN if scan else TEILE).items():
        q = scan_teil(film) if scan else dict(np.load(sorted(glob.glob(os.path.join(ordner, film + "_*.npz")))[-1]))
        if film == "BrustA":
            q = brust(); q["h"], q["w"] = brusthaare(q)
        if film.startswith("Stiel"):
            q = schuppe()
        if film == "LeibA":
            q = platten(q); q["h"], q["w"] = leibhaare(q)
        stab = "kiefer" if film.startswith("Kiefer") else lang is not None
        if lang is not None:                        # nah.py legt die Helligkeit der Beine in Alpha, im Spiel heißt Alpha "ist Bein"
            q["c"] = q["c"].copy(); q["c"][:, 0] = np.clip((q["c"][:, 3] - .28) / .72, 0, 1); q["c"][:, 3] = 1
            if film == "Schenkel":                  # der Ansatz an der Hüfte ist dunkel wie sie, nur das Knie ist hell
                q["c"][:, 0] *= np.clip((q["v"][:, 2] - .5) / 2.0, .12, 1)
            if film in ("Schenkel", "Schiene"):     # Knie nur wenig heller als das Bein, sonst sitzt dort eine orange Kugel
                q["c"][:, 0] *= .30                 # Knie fast in der Farbe des Beins, sonst sitzt dort eine Kugel
                if film == "Schiene":               # Farbe läuft zum Fuß hin weich ins Rotbraune, sonst sitzt dort ein harter Wechsel
                    q["c"][:, 0] = np.maximum(q["c"][:, 0], .42 * np.clip((q["v"][:, 2] - 5.8) / 3.4, 0, 1) ** 1.5)
                if film == "Schenkel":              # Schenkelring am Ansatz etwas heller; am Knie endet der Schenkel flach in der Schiene
                    z = q["v"][:, 2]; q["c"][:, 0] = np.maximum(q["c"][:, 0], .38 * np.clip((z - .1) / .15, 0, 1) * np.clip((.92 - z) / .10, 0, 1))
                    for k in "vh":
                        q[k] = q[k].astype(np.float64); z = q[k][..., 2]; q[k][..., 2] = np.where(z > 8.95, 8.95 + (z - 8.95) * .45, z)
                schlank(q, BEIN[film])
                if film == "Schiene":               # Sporn am Ende der Schiene
                    b = np.arange(6) * np.pi / 3; fuss = np.stack([.13 * np.cos(b), -.26 + .13 * np.sin(b), 0 * b + 9.0], 1); sv = np.concatenate([fuss, [[0, -.86, 10.75]]]); sf = np.array([(i, (i + 1) % 6, 6) for i in range(6)])
                    q["dazu"] = [(sv, np.concatenate([np.stack([np.cos(b), np.sin(b), 0 * b], 1), [[0, -.4, .9]]]), np.tile([.6, 0, 0, 1.], (7, 1)), sf)]
            if film == "Fuss":                      # Krallen etwas zierlicher, aus der Ferne sähen sie sonst wie Haken aus
                for k in "vh":                      # Haut und Härchen gleich, sonst schweben Härchen neben den Krallen
                    q[k] = q[k].astype(np.float64); z = q[k][..., 2]; t = np.clip(z - 12.2, 0, 1)
                    q[k][..., 0] *= 1 - .80 * t; q[k][..., 2] = z - .74 * t * (z - 12.2)
            if film in ("Geissel", "Fuss"):
                q["c"][:, 0] = q["c"][:, 0].mean() + (q["c"][:, 0] - q["c"][:, 0].mean()) * .15     # Glieder gehen auch farblich ineinander über
                if film == "Fuss":
                    q["c"][:, 0] *= .62
            if film == "Schaft":                    # schlanker und braun statt karamell
                q["c"][:, 0] *= .50
                for k in "vh":
                    q[k] = q[k].astype(np.float64); q[k][..., :2] *= .84
                q["dazu"] = [kappe([0, -.05, 10.62], [.555, .565, .50], q["c"][np.abs(q["v"][:, 2] - 10.2) < .3, 0].mean())]      # das Rohr endet offen mit gezacktem Rand, ganz nah sah man hinein
            if film == "Geissel":
                q["dazu"] = [kappe([*(q["v"][q["v"][:, 2] < .3][:, :2].max(0) + q["v"][q["v"][:, 2] < .3][:, :2].min(0)) / 2, .05], [.27, .27, .25], .54)]
        elif film == "Kiefer":
            q["c"] = np.tile([.42, 0, 0, 1], (len(q["v"]), 1)) - np.clip(q["v"][:, 2:] - .55, 0, 1) * [.7, 0, 0, 0]   # rotbraun, Zähne dunkler
            q["h"] = q["h"].astype(np.float64)      # einzelne überlange Borsten kürzen, im Spiel stehen nur wenige und sie fallen auf
            lang_h = np.linalg.norm(q["h"][:, 4] - q["h"][:, 0], axis=1)
            q["h"] = q["h"][:, :1] + (q["h"] - q["h"][:, :1]) * np.minimum(1, .19 / np.maximum(lang_h, 1e-6))[:, None, None]
            # feine Riefen kann das grobe Netz nicht zeigen, ihre Normalen sähen nur zerknittert aus: über die Nachbarschaft mitteln
            fein = q["n"].astype(np.float64); _, nb = cKDTree(q["v"]).query(q["v"], k=60)
            q["n"] = norm((fein[nb] * ((fein[nb] * fein[:, None]).sum(-1, keepdims=True) > .4)).sum(1))
        augen = None
        if film.startswith("Kopf"):
            q["c"] = q["c"].copy(); q["c"][:, 0] = 0  # Rot heißt in nah.py Kopfschild, im Spiel wäre es Gelenkhaut
            if scan:                                # Vorderrand über den Kiefern rotbraun wie auf den Fotos, sonst stößt Schwarz hart auf Braun
                q["c"][:, 0] = .34 * np.clip((q["v"][:, 2] - .030 + .25 * np.abs(q["v"][:, 0])) / .024, 0, 1) ** 1.5 * (q["c"][:, 1] < .01)
            # Waben der Augen (Abstand .001 bis .0017) macht das Material; im groben Netz gäben sie nur Dellen
            m = np.flatnonzero(q["c"][:, 1] > .01)          # auch der weiche Rand
            if len(m) > 20000:
                q["v"], q["n"] = q["v"].copy(), q["n"].copy()
                _, nb = cKDTree(q["v"][m]).query(q["v"][m], k=150)
                q["v"][m], q["n"][m] = q["v"][m][nb].mean(1), norm(q["n"][m][nb].mean(1))
                # der Teil des Augapfels tief im Kopf ist nie zu sehen und fräße die Hälfte der Dreiecke
                if q["c"][m, 1].min() < .1:
                    augen = np.zeros(len(q["v"]), bool); augen[m] = True
                    da = m[q["c"][m, 1] > .021]; ab, _ = cKDTree(q["v"][da]).query(q["v"][m])
                    weg = np.zeros(len(q["v"]), bool); weg[m[ab > .0045]] = True
                    q["f"] = q["f"][~weg[q["f"]].any(1)]
                    # Farbe und Glanz über 20 µm vom Rand her einblenden: das grobe Netz schneidet dort unruhig, das darf man nicht sehen
                    rand = q["v"][m[(q["c"][m, 1] > .021) & (q["c"][m, 1] < .12)]]; ab, _ = cKDTree(rand).query(q["v"][da])
                    q["c"][m, 1] = 0; q["c"][da, 1] = np.clip(ab / .0020, 0, 1)
                    q["v"][da] += q["n"][da] * .0004 * np.clip(ab / .002, 0, 1)[:, None]
                    if scan:                        # flacher gewölbt: als halbe Kugel wirkt das Auge im Spiel wie aufgesetzt
                        for sd in (-1, 1):
                            e = da[q["v"][da, 0] * sd > 0]; ra = rand[rand[:, 0] * sd > 0].mean(0); ac = norm(q["n"][e].astype(np.float64).mean(0)); hoch = ((q["v"][e] - ra) @ ac).clip(0)
                            q["v"][e] -= ac * .38 * hoch[:, None]; q["n"][e] = norm(q["n"][e] + ac * .55)
        if film == "KopfA" and np.ptp(q["v"][q["c"][:, 1] > .5][:, 2]) < .025:   # altes, kleines Auge: füllt den Augenrand
            q["v"] = q["v"].copy()
            for sd in (-1, 1):
                m = (q["c"][:, 1] > .5) & (q["v"][:, 0] * sd > 0)
                z = q["v"][m].mean(0); q["v"][m] = z + (q["v"][m] - z) * [1.05, 1.22, 1.25]
        for stufe, zahl in ((0, nah), (1, grob)):
            if not zahl:
                continue
            F = Form()
            if film.startswith("Leib"):
                v, n, f, c = gitter(q, 13, 14) if stufe else gitter(q, 40, zahl // 100, glatt=0 if film == "LeibA" else .72)
            elif film == "BrustA" and stufe:
                g = brust(13, 12, 5, 6); v, n, f, c = (g[k] for k in "vnfc")
            elif stufe and lang:
                v, n, f, c = stange(q, zahl // 10, 5, lang)
            elif film == "Fuss":
                v, n, f, c = fussrohr(q, 190)
            elif film == "Geissel":
                v, n, f, c = geissel(q)
            elif augen is not None:                 # Augen für sich, sonst nehmen ihre Randpunkte Farbe und Normale der Haut daneben
                am_auge = augen[q["f"]].any(1); za = 700 if stufe == 0 else 60
                (v, n, f, c), (v2, n2, f2, c2) = (vereinfachen(dict(q, f=q["f"][k]), z) for k, z in ((~am_auge, zahl - za), (am_auge, za)))
                v, n, f, c = np.concatenate([v, v2]), np.concatenate([n, n2]), np.concatenate([f, f2 + len(v)]), np.concatenate([c, c2])
            elif film == "KieferA":                 # Spitze und Zähne gestreckt vereinfachen, sonst bleibt vom Haken nur ein Klotz
                g = q["v"].astype(np.float64).copy(); g[:, 2] += 2.2 * np.maximum(g[:, 2] - .45, 0)
                v, n, f, c = vereinfachen(dict(q, v=g), zahl); v[:, 2] = np.where(v[:, 2] > .45, (v[:, 2] + 2.2 * .45) / 3.2, v[:, 2])
            else:
                v, n, f, c = vereinfachen(q, zahl)
            # Film-Maske -> Spiel: Punktaugen (B) sind Augen, B gehört im Spiel den Haaren
            c = np.stack([c[:, 0], np.maximum(c[:, 1], c[:, 2]), 0 * c[:, 0], c[:, 3]], -1)
            F.add(v, n, c, f)
            for a in q.get("dazu", ()):
                F.add(*a)
            if stufe == 0:
                haare(F, q, borsten, flaum, stab, len(teile))
            v, n, c, f = F.alles()
            if lang:
                g = np.array([dicke, dicke, 1 / lang])
                v = v * g; n = norm(n / g)
            assert len(v) < 65536
            lo, hi = v.min(0), v.max(0); sp = np.maximum(hi - lo, 1e-9)
            p = np.round((v - lo) / sp * 65535).astype("<u2")
            r = np.zeros(len(v), dtype=[("p", "<u2", 3), ("n", "u1", 2), ("c", "u1", 4)])
            r["p"], r["n"], r["c"] = p, oktaeder(n), np.clip(np.round(c * 255), 0, 255)
            teile.append((name, stufe, len(v), len(f), len(daten), lo, sp))
            daten += r.tobytes() + f.astype("<u2").tobytes()
            print("%-14s %d  %5d Dreiecke (%d Haut)  %5d Ecken" % (name, stufe, len(f), zahl, len(v)))
    text = base64.b64encode(bytes(daten)).decode()
    Z = 4000
    with open(ziel, "w", encoding="utf-8", newline="\n") as o:
        o.write("// Erzeugt von Tools/AntForm/backen.py aus den Film-Ameisen (Tools/IntroLab/kino/ameise.py). Nicht von Hand ändern.\n")
        o.write("// Je Ecke 12 Byte: Lage 3 × 16 Bit, Normale (Oktaeder) 2 × 8 Bit, Maske RGBA 4 × 8 Bit; danach je Dreieck 3 × 16 Bit.\n")
        if scan:
            o.write("// Kopf und Kiefer: bearbeitet nach dem Mikro-CT-Scan CASENT0745066 (Lasius niger), J. Katzke et al., Antscan, KIT und OIST, 2025,\n// doi.org/10.35097/aafvmfcce5xub3pp, CC BY 4.0. Die Nennung ist Pflicht, siehe Tools/IntroLab/kino/scan/QUELLE.md.\n")
        else:
            o.write("// Brust der Arbeiterin: bearbeitet nach dem Mikro-CT-Scan CASENT0745066 (Lasius niger), J. Katzke et al., Antscan, KIT und OIST, 2025,\n// doi.org/10.35097/aafvmfcce5xub3pp, CC BY 4.0. Die Nennung ist Pflicht, siehe Tools/IntroLab/kino/scan/QUELLE.md.\n")
            o.write("struct AF_Teil { Part part; int stufe; int ecken; int dreiecke; int ab; float lo[3]; float sp[3]; };\n")
        o.write("static const int %s_Bytes = %d;\n" % (vor, len(daten)))
        o.write("static const AF_Teil %s_Teile[] = {\n" % vor)
        for n, st, a, b, ab, lo, sp in teile:
            o.write("    { Part::%s, %d, %d, %d, %d, { %s }, { %s } },\n" % ("MandibleR" if n == "Mandible" else n, st, a, b, ab,
                    ", ".join("%.7ff" % x for x in lo), ", ".join("%.7ff" % x for x in sp)))
        o.write("};\nstatic const char* const %s_Text[] = {\n" % vor)
        for i in range(0, len(text), Z):
            o.write('"%s",\n' % text[i:i + Z])
        o.write("};\n")
    print("%d Teile, %.0f KB Daten, %.0f KB Datei" % (len(teile), len(daten) / 1024, os.path.getsize(ziel) / 1024))


if __name__ == "__main__":
    main(sys.argv[1])
