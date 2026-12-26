# -*- coding: utf-8 -*-
"""Waldstreu und Wurzeln aus Foto-Scans (Poly Haven, CC0): python3 streu_backen.py   (danach out/biotop.blend für die Vorschau)
  SM_Falllaub_*  einzelne Buchenblätter, aus forest_floor ausgeschnitten, trocken gewölbt, gerollt, verdreht
  SM_Streu_*     Flecken Laubstreu mit dem echten Relief des Scans, am Rand sinken sie unter die Erde: der Umriss folgt den Blättern
  SM_Wurzel_*    Wurzelfilz unter der Grasnarbe (A bis D) und einzelne verzweigte Wurzeln (E bis G)
Die Scans (8k) lädt quellen_laden.py."""
import json
import math
import os

import bpy
import numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.spatial import ConvexHull

import backen as b
import biotop_backen as bb
import tiefe as t

Image.MAX_IMAGE_PIXELS = None


def scan(a, art, grau=False):
    im = Image.open(os.path.join(b.SRC, a, "textures", "%s_%s_8k.jpg" % (a, art)))
    return np.asarray(im.convert("L" if grau else "RGB"), np.float32) / 255


def sichern(name, farbe, normal, maske):
    for art, a, q in (("farbe", farbe, 90), ("normal", normal, 90), ("maske", maske, 88)):
        Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(b.OUT, "T_Deko_%s_%s.jpg" % (name, art)), quality=q, subsampling=0)


LAUBBRAUN = np.array([1.36, 0.93, 0.50], np.float32)       # trockenes Buchenlaub, Helligkeit 1


def farbton(c, satt, hell, braun, ton=LAUBBRAUN):
    """Linear: Sättigung satt, dann zum Anteil braun auf die Farbe von trockenem Laub (die Scans sind rötlich oder goldgelb)."""
    l = c ** 2.2
    g = (l @ np.array([0.30, 0.59, 0.11], np.float32))[..., None]
    x = g + (l - g) * satt
    return np.clip((x * (1 - braun) + g * np.asarray(ton, np.float32) * braun) * hell, 0, 1) ** (1 / 2.2)


# ------------------------------------------------------------------ einzelne Blätter
BLAETTER = [305, 1355, 1142, 1133, 1316, 36, 696, 1431, 623, 508, 714, 265, 1003, 899, 1297, 737]      # Nummern der Blätter im Scan
ZELLE = 512
OCKER, ROT, GRAU, DUNKEL = (1.42, 0.93, 0.40), (1.55, 0.86, 0.48), (1.22, 0.96, 0.66), (1.30, 0.94, 0.62)
# je Blatt: Sättigung, Anteil Farbton, Helligkeit, Farbton
ALTER = [(0.6, 0.80, 0.62, OCKER), (0.5, 0.80, 0.70, ROT), (0.5, 0.88, 0.30, DUNKEL), (0.4, 0.85, 0.66, GRAU),
         (0.7, 0.62, 0.72, OCKER), (0.5, 0.85, 0.42, ROT), (0.5, 0.85, 0.52, LAUBBRAUN), (0.4, 0.90, 0.24, DUNKEL),
         (0.7, 0.66, 0.60, OCKER), (0.4, 0.88, 0.50, GRAU), (0.6, 0.82, 0.55, ROT), (0.5, 0.88, 0.34, DUNKEL),
         (0.6, 0.78, 0.80, LAUBBRAUN), (0.5, 0.85, 0.40, ROT), (0.4, 0.88, 0.60, GRAU), (0.6, 0.80, 0.50, OCKER)]


def falllaub():
    c, d, n = scan("forest_floor", "diff"), scan("forest_floor", "disp", True), scan("forest_floor", "nor_gl")
    c2 = nd.uniform_filter(c, (9, 9, 1))
    m = (c2.max(2) - c2.min(2)) / (c2.max(2) + 1e-3) > 0.62
    m = nd.binary_fill_holes(nd.binary_closing(nd.binary_opening(m, iterations=4), iterations=6))
    l, _ = nd.label(m)
    ort = nd.find_objects(l)
    A = 4 * ZELLE
    farbe, normal, alpha, hoehe = np.zeros((A, A, 3), np.float32), np.zeros((A, A, 3), np.float32) + (0.5, 0.5, 1.0), np.zeros((A, A), np.float32), np.zeros((A, A), np.float32)
    lang = []
    for k, i in enumerate(BLAETTER):
        s = tuple(slice(max(0, x.start - 6), x.stop + 6) for x in ort[i - 1])
        a = nd.gaussian_filter((l[s] == i).astype(np.float32), 1.6)
        auf = (ZELLE - 40) / max(a.shape)
        gross = lambda x: np.stack([nd.zoom(x[..., q], auf, order=1) for q in range(3)], -1) if x.ndim == 3 else nd.zoom(x, auf, order=1)
        innen = nd.binary_erosion(l[s] == i, iterations=4)
        # Farbe über den Rand hinaus ziehen, sonst schimmert der Beton in den Kanten
        nah = nd.distance_transform_edt(~innen, return_distances=False, return_indices=True)
        cz, nz, az, hz = gross(c[s][nah[0], nah[1]]), gross(n[s][nah[0], nah[1]]), gross(a), gross(nd.gaussian_filter(d[s][nah[0], nah[1]], 4))
        h, w = az.shape
        y, x = ZELLE * (k // 4) + (ZELLE - h) // 2, ZELLE * (k % 4) + (ZELLE - w) // 2
        # verschieden alt: ocker, rotbraun, grau verwittert, fast schwarz vermodert
        satt, ton, hell, braun = ALTER[k]
        # Adern des Fotos deutlicher, dazu Stockflecken: Laub ist nie gleichmäßig wie Leder
        scharf = lambda v, weite: v - np.stack([nd.gaussian_filter(v[..., q], weite) for q in range(3)], -1)
        cz = np.clip(cz + 0.22 * scharf(cz, 9) + 0.10 * scharf(cz, 3), 0.01, 1)
        nz = np.concatenate([np.clip(0.5 + (nz[..., :2] - 0.5) * 1.7, 0, 1), nz[..., 2:]], -1)
        frng = np.random.default_rng(300 + k)
        wolke = lambda weite: (lambda v: (v - v.mean()) / v.std())(nd.gaussian_filter(frng.standard_normal(az.shape), weite))
        faul = np.clip(0.9 * (0.6 * wolke(34) + 0.5 * wolke(9)) - (0.1 if k % 3 else 0.7), 0, 1)
        punkte = np.clip(2.2 * wolke(3.2) - 4.6, 0, 1)
        cz = cz * (1 - 0.30 * faul - 0.35 * punkte)[..., None]
        if k % 5 in (1, 3):                                    # Fraß und Löcher
            loch = np.clip(1.4 * wolke(13) + 0.5 * wolke(5) - 2.55, 0, 1)
            az = az * (1 - np.clip(loch * 6, 0, 1))
            cz = cz * (1 - 0.5 * np.clip(nd.gaussian_filter(np.clip(loch * 6, 0, 1), 5) * 2, 0, 1))[..., None]
        # Bilddreieck: Zelle ganz füllen (Rand in Blattfarbe), dann ausschneiden
        z = (slice(ZELLE * (k // 4), ZELLE * (k // 4 + 1)), slice(ZELLE * (k % 4), ZELLE * (k % 4 + 1)))
        farbe[z] = farbton(cz[innen_mitte(az)][None].mean(1), satt, hell, ton, braun)
        farbe[y:y + h, x:x + w] = farbton(cz, satt, hell, ton, braun)
        normal[y:y + h, x:x + w] = nz
        alpha[y:y + h, x:x + w] = az
        hoehe[y:y + h, x:x + w] = hz - np.median(hz[az > 0.5])
        lang.append(max(h, w) / ZELLE)
    maske = np.stack([np.ones((A, A)), np.full((A, A), 0.80) - 0.15 * (farbe.mean(2) < 0.18), alpha], -1)
    sichern("falllaub", farbe, normal, maske)
    al, no = alpha.astype(np.float64), np.asarray(normal * 255, np.float64)
    rng = np.random.default_rng(7)
    for k in range(16):
        q = 22
        g = np.linspace(-0.5, 0.5, q + 1)
        P = [(x, y, 0.0) for y in g for x in g]
        F = [(j * (q + 1) + i, j * (q + 1) + i + 1, (j + 1) * (q + 1) + i + 1, (j + 1) * (q + 1) + i) for j in range(q) for i in range(q)]
        me = bpy.data.meshes.new("blatt")
        me.from_pydata(P, [], F)
        uv = me.uv_layers.new(name="UVMap")
        ecke = np.empty(len(me.loops), np.int32)
        me.loops.foreach_get("vertex_index", ecke)
        p = np.array(P)[ecke]
        U = np.c_[(k % 4 + 0.5 + p[:, 0]) / 4, 1 - (k // 4 + 0.5 - p[:, 1]) / 4]
        uv.data.foreach_set("uv", U.ravel())
        aus = t.echtes_blatt(me, al, lies_normal(no), 1, 0.010, relief=0.6)
        c3 = np.empty(len(aus.vertices) * 3, np.float32)
        aus.vertices.foreach_get("co", c3)
        c3 = c3.reshape(-1, 3).astype(np.float64)
        c3 = woelben(c3, k, rng)
        c3 -= (np.median(c3[:, 0]), np.median(c3[:, 1]), np.percentile(c3[:, 2], 4))
        c3 *= 2.6 / max(np.ptp(c3[:, 0]), np.ptp(c3[:, 1])) * (0.80 + 0.45 * rng.random())
        aus.vertices.foreach_set("co", c3.astype(np.float32).ravel())
        # Eckenfarbe: Blatt liegt still (G = B = 0), unten im Schatten etwas dunkler
        f = np.ones((len(c3), 4), np.float32)
        f[:, 0] = np.clip(0.72 + 0.5 * c3[:, 2] / max(np.ptp(c3[:, 2]), 0.2), 0.6, 1.0)
        f[:, 1:3] = 0
        aus.color_attributes[0].data.foreach_set("color", f.ravel())
        aus.update()
        bb.schreiben("SM_Falllaub_" + "ABCDEFGHIJKLMNOP"[k], aus, "falllaub")


def innen_mitte(a):
    return a > 0.8


def lies_normal(no):
    return no


def woelben(P, k, rng):
    """Trockene Blätter: Längsrolle, hochgebogene Spitze, Verdrehung, Knitter. Alles um die Mittelachse der Form."""
    xy = P[:, :2] - P[:, :2].mean(0)
    w, v = np.linalg.eigh(np.cov(xy.T))
    s, q = xy @ v[:, 1], xy @ v[:, 0]                       # längs, quer
    z = P[:, 2].copy()
    L, B = np.abs(s).max(), np.abs(q).max()
    rolle, spitze, dreh, knit = [(0.7, 0.5, 0.2, 0.020), (2.3, 0.3, 0.3, 0.030), (0.4, 1.6, 0.0, 0.025), (1.3, 0.8, 0.7, 0.035)][k % 4]
    if k in (6, 13):
        rolle = 4.2                                            # fast zum Röhrchen gerollt
    rolle *= 0.8 + 0.4 * rng.random()
    # quer rollen: Bogen mit Winkel rolle über die halbe Breite, zur Spitze stärker
    th = rolle * (0.75 + 0.35 * s / L) * q / B
    r = B / np.maximum(rolle * (0.75 + 0.35 * s / L), 1e-3)
    q2, z2 = r * np.sin(th), r * (1 - np.cos(th))
    q2, z2 = q2 - z * np.sin(th), z2 + z * np.cos(th)
    # längs hochbiegen
    e = np.maximum(s / L, -0.2)
    ph = spitze * np.clip(e, 0, 1) ** 2
    s2 = s - 0.35 * L * np.clip(e, 0, 1) * (1 - np.cos(ph)) - z2 * np.sin(ph)
    z3 = z2 * np.cos(ph) + 0.55 * L * np.clip(e, 0, 1) ** 1.3 * np.sin(ph)
    # verdrehen
    al = dreh * s / L
    q3, z4 = q2 * np.cos(al) - z3 * np.sin(al), q2 * np.sin(al) + z3 * np.cos(al)
    f1, f2, o = 9 + 6 * rng.random(), 7 + 6 * rng.random(), rng.random(4) * 6.28
    z4 += knit * (np.sin(f1 * s2 + o[0]) * np.sin(f2 * q + o[1]) + 0.5 * np.sin(2.3 * f1 * q + o[2]) * np.sin(1.9 * f2 * s + o[3]))
    return np.c_[s2, q3, z4]


# ------------------------------------------------------------------ Flecken Laubstreu
STREU = {   # Satz: (Scan, Ausschnitte (x, y) in Bildpunkten, Kante, cm im Spiel, Hub cm je Einheit, Farbe)
    "streu1": ("leaves_forest_ground", [(3000, 1200), (900, 4300), (5200, 5600), (5600, 2300)], 1100, 8.5, 1.05, (0.45, 0.70, 0.45)),
    "streu2": ("winter_leaves", [(4600, 2200), (1200, 1400), (6200, 5200), (2600, 5800)], 1100, 9.5, 1.25, (0.8, 0.88, 0.72)),
}


def bunt(c, ton, k):
    """Ein Flecken Laub hat nie nur einen Braunton: Felder in Blattgröße wechseln zwischen ocker, rotbraun, grau und fast schwarz."""
    rng = np.random.default_rng(500 + k)
    n = lambda weite: (lambda v: (v - v.mean()) / v.std())(nd.gaussian_filter(rng.standard_normal(c.shape[:2]), weite))
    satt, hell, braun = ton
    # Blattgrenzen: grob nach Helligkeit des Fotos verzerrt, dann folgen die Felder eher den Blättern als einem Nebel
    bild = nd.gaussian_filter(c.mean(2), 14)
    feld = n(55) + 1.6 * (bild - bild.mean()) / (bild.std() + 1e-6)
    arten = [(DUNKEL, 0.34), (ROT, 0.62), (LAUBBRAUN, 0.95), (GRAU, 1.02), (OCKER, 1.22)]
    lage = np.clip((np.argsort(np.argsort(feld.ravel())).reshape(feld.shape) / feld.size) * len(arten), 0, len(arten) - 0.001)
    aus = np.zeros_like(c)
    for i, (t_, h_) in enumerate(arten):
        w = np.clip(1.25 - np.abs(lage - i - 0.5) * 1.5, 0, 1)[..., None]
        aus += w * farbton(c, satt, hell * h_, braun, t_)
        if i == 0:
            summe = w.copy()
        else:
            summe += w
    return aus / np.maximum(summe, 1e-3)


def streu():
    for satz, (a, orte, kante, cm, hub, ton) in STREU.items():
        c, d, n = scan(a, "diff"), scan(a, "disp", True), scan(a, "nor_gl")
        A = 2048
        Z = A // 2
        farbe, normal, maske = np.zeros((A, A, 3), np.float32), np.zeros((A, A, 3), np.float32), np.ones((A, A, 3), np.float32)
        for k, (x, y) in enumerate(orte):
            s = (slice(y, y + kante), slice(x, x + kante))
            klein = lambda v: np.asarray(Image.fromarray((np.clip(v, 0, 1) * 255).astype(np.uint8)).resize((Z, Z), Image.LANCZOS), np.float32) / 255
            z = (slice(Z * (k // 2), Z * (k // 2 + 1)), slice(Z * (k % 2), Z * (k % 2 + 1)))
            hoch = nd.gaussian_filter(d[s], 1.0)
            # Tiefe zwischen den Blättern: dunkel, wo viel darüber liegt
            ao = np.clip(1.0 - 2.2 * np.maximum(nd.gaussian_filter(hoch, 22) - hoch, 0) - 1.6 * np.maximum(nd.gaussian_filter(hoch, 7) - hoch, 0), 0.25, 1)
            col = bunt(c[s], ton, k)
            # helle Blätter stechen sonst wie Papier heraus
            l = col.mean(2, keepdims=True)
            col = col * np.where(l > 0.42, (0.42 + 0.35 * (l - 0.42)) / np.maximum(l, 1e-3), 1.0)
            farbe[z], normal[z] = klein(col * (0.55 + 0.45 * ao[..., None])), klein(n[s])
            maske[z] = np.stack([klein(ao), np.full((Z, Z), 0.85, np.float32), np.ones((Z, Z), np.float32)], -1)
            q = 230
            g = (np.arange(q + 1) + 0.0) / q
            X, Y = np.meshgrid(g, g)                          # Y nach unten im Bild
            H = nd.map_coordinates(nd.gaussian_filter(hoch, 2.0), [Y * (kante - 1), X * (kante - 1)], order=1)
            H = H - np.percentile(H, 20)
            r = np.hypot(X - 0.5, Y - 0.5) * 2
            wk = np.arctan2(Y - 0.5, X - 0.5)
            r = r / (0.93 + 0.07 * np.sin(3 * wk + k) + 0.05 * np.sin(7 * wk + 2.1 * k))
            fall = np.clip((r - 0.52) / 0.44, 0, 1.6) ** 1.5
            zz = H * hub * 1.7 * (1 - 0.35 * np.clip(fall, 0, 1)) - 0.62 * fall
            P = np.c_[(X.ravel() - 0.5) * cm, (0.5 - Y.ravel()) * cm, zz.ravel()]
            i, j = np.meshgrid(np.arange(q), np.arange(q))
            o = (j * (q + 1) + i).ravel()
            F = np.c_[o, o + q + 1, o + q + 2, o + 1]
            F = F[(P[F, 2] > -0.30).any(1)]
            # Zwischen zwei Blättern keine senkrechte Fläche mit verzogenem Bild: dort klafft ein Spalt, darunter liegt dunkler Humus
            F = np.r_[F[:, [0, 1, 2]], F[:, [0, 2, 3]]]
            F = F[np.ptp(P[F, 2], axis=1) < 2.2 * cm / q]
            auf, neu = np.unique(F, return_inverse=True)
            F, P = neu.reshape(-1, 3), P[auf]
            P = rand_glatt(P, F, 6)
            uv = np.c_[(k % 2 + P[:, 0] / cm + 0.5) / 2, 1 - (k // 2 + 0.5 - P[:, 1] / cm) / 2]
            me = netz("streu", P, F, uv)
            # Die Normale zeigt gerade nach oben, das Relief steckt im Normalenbild (sonst zählte es doppelt)
            me.normals_split_custom_set_from_vertices(np.tile((0.0, 0.0, 1.0), (len(auf), 1)).tolist())
            bb.schreiben("SM_Streu_" + "ABCDEFGH"[k + (4 if satz == "streu2" else 0)], me, satz)
        sichern(satz, farbe, normal, maske)


def rand_glatt(P, F, runden):
    """Blattränder folgen sonst dem Raster wie eine Säge: Randpunkte mitteln sich mit ihren Nachbarn am Rand."""
    k = np.sort(np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]], axis=1)
    k, n = np.unique(k, axis=0, return_counts=True)
    k = k[n == 1]
    for _ in range(runden):
        s, z = np.zeros_like(P), np.zeros(len(P))
        for a, b_ in ((0, 1), (1, 0)):
            np.add.at(s, k[:, a], P[k[:, b_]])
            np.add.at(z, k[:, a], 1)
        m = z > 0
        P = P.copy()
        P[m] = 0.45 * P[m] + 0.55 * s[m] / z[m][:, None]
    return P


def netz(name, P, F, uv, licht=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(np.asarray(P).tolist(), [], np.asarray(F).tolist())
    lage = me.uv_layers.new(name="UVMap")
    ecke = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", ecke)
    lage.data.foreach_set("uv", np.asarray(uv, np.float32)[ecke].ravel())
    f = np.ones((len(P), 4), np.float32)
    if licht is not None:
        f[:, 0] = licht
    me.color_attributes.new("Licht", "FLOAT_COLOR", "POINT").data.foreach_set("color", f.ravel())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.update()
    return me


# ------------------------------------------------------------------ Wurzeln
def wurzelbild():
    """Rinde junger Wurzeln: längs gefasert, mit Querrunzeln und Erdresten (Bild 512 x 1024, längs kachelbar)."""
    rng = np.random.default_rng(3)
    w = lambda sy, sx: nd.gaussian_filter(rng.standard_normal((1024, 512)), (sy, sx), mode="wrap")
    n = lambda a: (a - a.mean()) / a.std()
    faser, runzel, fleck = n(w(40, 1.6)), n(w(1.4, 14)), n(w(26, 22))
    h = 0.6 * faser + 0.35 * runzel + 0.4 * fleck
    ton = np.array([0.105, 0.066, 0.038])[None, None] * np.exp(0.26 * h)[..., None]
    erde = np.clip(1.6 * n(w(9, 9)) - 0.9, 0, 1)[..., None]
    ton = ton * (1 - 0.65 * erde) + np.array([0.050, 0.032, 0.020]) * 0.65 * erde
    gx, gy = -np.gradient(h, axis=1) * 0.55, np.gradient(h, axis=0) * 0.55
    nn = np.stack([gx, gy, np.ones_like(gx)], -1)
    nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
    sichern("wurzel", np.clip(ton, 0, 1) ** (1 / 2.2), nn * 0.5 + 0.5, np.stack([np.clip(1 + 0.12 * h, 0.5, 1), np.full_like(h, 0.86), np.ones_like(h)], -1))


def rohr(P, R, seiten, teile):
    """Rohr um eine Linie, Enden spitz. teile = (Punkte, Flächen, UV) wird verlängert."""
    P, R = np.asarray(P), np.asarray(R)
    T = np.gradient(P, axis=0)
    T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9
    n = np.cross(T[0], (0.3, 0.9, 0.2))
    ring = []
    start = sum(len(x) for x in teile[0])
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    U = []
    for i in range(len(P)):
        n = n - T[i] * (n @ T[i])
        n /= np.linalg.norm(n) + 1e-9
        q = np.cross(T[i], n)
        w = np.linspace(0, 2 * np.pi, seiten + 1)
        ring.append(P[i] + R[i] * (np.cos(w)[:, None] * n + np.sin(w)[:, None] * q))
        U.append(np.c_[w / (2 * np.pi) * min(1.0, R[0] * 8 + 0.12), np.full(seiten + 1, s[i] / 3.0)])
    teile[0].append(np.concatenate(ring))
    teile[2].append(np.concatenate(U))
    k = seiten + 1
    teile[1].append(np.array([(start + i * k + j, start + i * k + j + 1, start + (i + 1) * k + j + 1, start + (i + 1) * k + j) for i in range(len(P) - 1) for j in range(seiten)]))


def ast(rng, teile, p, richtung, lang, r0, stufe, zug=(0, 0, -0.05), wirr=0.35, seiten=6, wand=True, kinder=1.0):
    """Eine Wurzel wächst in kleinen Schritten, wird dünner, verzweigt sich. y = 0 ist die Erdwand, +y zeigt nach außen."""
    n = max(6, int(lang / 0.10))
    ds = lang / n
    v = np.asarray(richtung, float)
    v /= np.linalg.norm(v)
    P, R = [np.asarray(p, float)], [r0]
    dreh = rng.normal(size=3)
    for i in range(n):
        dreh = 0.80 * dreh + 0.60 * rng.normal(size=3)
        v = v + wirr * math.sqrt(ds) * dreh + np.asarray(zug) * ds * 6
        if wand:                                               # bleibt nah an der Wand, taucht ab und zu ein
            v[1] -= 1.6 * ds * (P[-1][1] - 0.03 - 0.10 * math.sin(3 * P[-1][2] + 5 * P[-1][0]))
        v /= np.linalg.norm(v)
        P.append(P[-1] + v * ds)
        R.append(r0 * (1 - 0.80 * ((i + 1) / n) ** 1.1) * (1 + 0.10 * rng.normal()))
    R[-1] = r0 * 0.05
    rohr(P, np.maximum(R, 0.002), seiten, teile)
    if stufe > 0:
        for _ in range(max(1, int(kinder * lang * (2.2 if stufe > 1 else 2.8)))):
            i = int(rng.integers(1, n))
            quer = rng.normal(size=3) * (1, 0.45, 0.7)
            ast(rng, teile, P[i], 0.55 * (P[i] - P[i - 1]) / ds + 0.8 * quer / (np.linalg.norm(quer) + 1e-6), lang * rng.uniform(0.18, 0.48), R[i] * rng.uniform(0.35, 0.62), stufe - 1, zug, wirr * 1.3, 4, wand, kinder)


def wurzeln():
    wurzelbild()
    for k in range(7):
        rng = np.random.default_rng(40 + k)
        teile = ([], [], [])
        if k < 4:                                              # Filz: viele feine Fäden hängen unter der Narbe
            breit = (2.6, 3.2, 2.0, 2.8)[k]
            for _ in range((60, 75, 46, 64)[k]):
                x = rng.normal() * breit * 0.36
                lang = (0.5 + 2.6 * rng.random() ** 2.2) * (1.0, 1.25, 1.5, 0.75)[k]
                ast(rng, teile, (x, rng.uniform(-0.06, 0.10), rng.uniform(-0.12, 0.10)), (0.35 * rng.normal(), 0.25 * rng.normal(), -1), lang, 0.006 + 0.016 * rng.random() ** 2.5, 1 if rng.random() < 0.45 else 0, (0, 0, -0.10), 0.55, 4, True, 0.8)
            for _ in range(3):
                ast(rng, teile, (rng.normal() * breit * 0.3, 0.0, 0.0), (0.7 * rng.normal(), 0.2, -1), 2.2 + 1.6 * rng.random(), 0.030 + 0.02 * rng.random(), 2, (0, 0, -0.06), 0.45, 6)
        elif k < 6:
            lang, r0, ri = ((7.0, 0.16, (1.0, 0.1, -0.45)), (5.5, 0.11, (0.35, 0.1, -1.0)))[k - 4]
            ast(rng, teile, (-0.4 * lang * ri[0], -0.10, 0.0), ri, lang, r0, 3, (0, 0, -0.012), 0.42, 10, True, 0.55)
        else:                                                  # ein Glied, 1 cm lang, 2,5 mm Halbmesser: Erdwand.cpp reiht sie zu Wurzeln, die der Wand folgen
            z = np.linspace(-0.5, 0.5, 17)
            r = 0.25 * np.sqrt(np.clip(1 - (np.abs(z) / 0.505) ** 5, 0, 1)) * (1 + 0.05 * np.sin(9 * z + 1) + 0.03 * np.sin(23 * z))
            rohr(np.c_[0.012 * np.sin(7 * z), 0.012 * np.cos(5 * z), z], np.maximum(r, 0.004), 14, teile)
        P, F, U = np.concatenate(teile[0]), np.concatenate(teile[1]), np.concatenate(teile[2])
        me = netz("wurzel", P, F, U, np.clip(1 + 0.08 * P[:, 1], 0.7, 1))
        bb.schreiben("SM_Wurzel_" + "ABCDEFG"[k], me, "wurzel")


def broesel():
    """Handvoll Krümel aller Größen (rund 9 mm breit, z zeigt aus der Erde heraus): Damit ist die Abbruchkante durch und durch bröselig."""
    from mathutils import Vector
    for k in range(3):
        rng = np.random.default_rng(700 + k)
        formen = []
        for i in range(6):
            me = b.krume(60 + 7 * k + i, 3, 1.6)
            me.calc_loop_triangles()
            F = np.array([d.vertices[:] for d in me.loop_triangles])
            P = np.array([v.co[:] for v in me.vertices])
            P = P - P.mean(0)
            formen.append((P / np.abs(P).max(), F))
        PP, FF, n = [], [], 0
        for i in range(190):
            g = 0.012 + 0.074 * rng.random() ** 3.8
            w, r = rng.random() * 6.283, 0.46 * rng.random() ** 0.62 * (1 - 0.5 * g / 0.09)
            P, F = formen[int(rng.integers(6))]
            Q, _ = np.linalg.qr(rng.normal(size=(3, 3)))
            Q *= np.sign(np.linalg.det(Q))
            P = (P * g * rng.uniform(0.55, 1.0, 3)) @ Q.T + (r * math.cos(w), r * math.sin(w), g * rng.uniform(-0.45, 0.55) + 0.05 * max(0, 0.4 - r) * rng.random())
            PP.append(P); FF.append(F + n); n += len(P)
        P, F = np.concatenate(PP), np.concatenate(FF)
        me = netz("broesel", P, F, np.zeros((len(P), 2), np.float32))
        me.color_attributes[0].name = "Sauber"
        bb.schreiben("SM_Broesel_" + "ABC"[k], me, "krume")


if __name__ == "__main__":
    import sys
    nur = sys.argv[1:]
    bpy.ops.wm.open_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
    for teil in (falllaub, streu, wurzeln, broesel):
        if not nur or teil.__name__ in nur:
            teil()
    p = os.path.join(b.OUT, "deko.json")
    alles = json.load(open(p, encoding="utf-8"))
    alles.update(bb.fertig)
    json.dump(alles, open(p, "w", encoding="utf-8"), indent=1, sort_keys=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
