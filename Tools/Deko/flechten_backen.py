# -*- coding: utf-8 -*-
"""Flechten auf Felsen und Totholz: python3 flechten_backen.py   (braucht out/biotop.blend mit den fertigen Felsen)
Je Stein ein eigenes Netz SM_Flechten_<Stein>, genau über seine Form gelegt: gleiche Lage, Drehung und Größe wie der Stein.
Ein Lager besteht aus Schollen (Voronoi-Zellen). Welche Scholle dazugehört, entscheidet ihre Mitte, der Rand folgt also den Schollen.
UV.x = Art + 0,1 + 0,8 * Ton (Farben je Art in FLECHTE_HLSL, ae_deko.py), Eckenfarbe R = Licht zwischen den Schollen."""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from scipy.spatial import cKDTree

import backen as b
import biotop_backen as bb
import streu_backen as sb

# Art: Schollengröße (cm), Höhe, Streckung nach außen, Anteil mit Fruchtkörpern, Halbmesser von/bis
ARTEN = [
    (0.031, 0.0050, 1.0, 0.16, 0.10, 0.42),    # 0 graue Krustenflechte, dunkle Fruchtkörper
    (0.027, 0.0045, 1.0, 0.25, 0.10, 0.38),    # 1 Landkartenflechte, gelbgrün mit schwarzem Lager
    (0.046, 0.0085, 3.0, 0.04, 0.16, 0.46),    # 2 Blattflechte, graugrün, Lappen strahlen nach außen
    (0.030, 0.0070, 2.0, 0.22, 0.05, 0.12),    # 3 Gelbflechte, orange, klein
]


def lager(rng, bvh, mitte, n, art, R, h):
    """Ein Lager auf dem Stein. Ecken, Dreiecke, Ton, Licht."""
    zelle, hoch, streck, frucht = ARTEN[art][:4]
    m = int(R * 1.25 / h) + 1
    x, y = np.meshgrid(np.arange(-m, m + 1) * h, np.arange(-m, m + 1) * h)
    p = np.stack([x.ravel(), y.ravel()], 1) + rng.uniform(-0.25, 0.25, ((2 * m + 1) ** 2, 2)) * h
    k = int(R * 1.5 / zelle) + 2
    gx, gy = np.meshgrid(np.arange(-k, k + 1), np.arange(-k, k + 1))
    saat = np.stack([gx.ravel() + 0.5 * (gy.ravel() % 2), gy.ravel() * 0.87], 1) * zelle + rng.uniform(-0.38, 0.38, (gx.size, 2)) * zelle
    if streck > 1:                                             # Lappen: nach außen länger als breit
        l = np.linalg.norm(saat, axis=1, keepdims=True) + 1e-6
        saat = saat[rng.random(len(saat)) < 1.0 / math.sqrt(streck) + 0.15]
        l = np.linalg.norm(saat, axis=1, keepdims=True) + 1e-6
    w = np.arctan2(saat[:, 1], saat[:, 0])
    ph = rng.random(4) * 6.283
    rand = R * (0.86 + 0.13 * np.sin(2 * w + ph[0]) + 0.10 * np.sin(5 * w + ph[1]) + 0.07 * np.sin(9 * w + ph[2]))
    l = np.linalg.norm(saat, axis=1)
    dabei = l < rand * (1 + rng.normal(0, 0.07, len(l)))
    dabei &= rng.random(len(l)) > np.clip((l / rand - 0.75) * 1.0, 0, 0.35)       # nach außen einzelne Lücken
    if R > 0.22 and rng.random() < 0.5:                        # alte Lager brechen in der Mitte aus
        dabei &= ~((l < R * rng.uniform(0.25, 0.45)) & (rng.random(len(l)) < 0.8))
    _, idx = cKDTree(saat).query(p, k=min(7, len(saat)))
    d = p[:, None, :] - saat[idx]
    if streck > 1:
        e = saat[idx] / (np.linalg.norm(saat[idx], axis=2, keepdims=True) + 1e-6)
        laengs = (d * e).sum(2, keepdims=True)
        d = d - laengs * e * (1 - 1 / streck)
    dist = np.linalg.norm(d, axis=2)
    o = np.argsort(dist, axis=1)[:, :2]
    z = np.arange(len(p))
    f1, f2 = dist[z, o[:, 0]], dist[z, o[:, 1]]
    c = idx[z, o[:, 0]]
    aussen = ~dabei[idx[z, o[:, 1]]]
    fuge = np.clip((f2 - f1) / (0.42 * zelle), 0, 1)
    hoehe, fuge = fuge, np.where(aussen, np.maximum(fuge, 0.75), fuge)      # am Rand läuft das Lager dünn aus, ohne dunklen Saum
    drin = dabei[c]
    stufe = rng.uniform(0.75, 1.2, len(saat))[c]
    H = hoch * stufe * np.sqrt(hoehe) if art != 2 else hoch * stufe * (0.35 + 0.65 * np.sqrt(hoehe)) * (0.55 + 0.6 * np.clip(np.linalg.norm(p, axis=1) / R, 0, 1))
    ton = 0.62 + 0.16 * rng.standard_normal(len(saat))[c] + 0.10 * rng.standard_normal(len(p)) * 0.5
    ton = ton * (0.35 + 0.65 * fuge) if art != 1 else ton * np.clip(fuge * 1.6, 0.05, 1)
    if art == 2:
        ton += 0.18 * np.clip(np.linalg.norm(p, axis=1) / R - 0.6, 0, 0.4) / 0.4           # frische, helle Lappenspitzen
    traegt = (rng.random(len(saat)) < frucht)[c]
    q = f1 / (0.36 * zelle)                                    # Fruchtkörper: dunkle Scheibe mit erhabenem hellem Rand
    scheibe, wulst = traegt & (q < 0.72), traegt & (q >= 0.72) & (q < 1.15)
    ton = np.where(scheibe, 0.04, np.where(wulst, 0.95, ton))
    H = np.where(scheibe, hoch * 1.15, np.where(wulst, hoch * 1.45, H))
    licht = np.clip(0.45 + 0.55 * fuge, 0, 1)
    H = np.where(drin, H, -0.003)
    # auf den Stein legen
    t1 = n.orthogonal().normalized()
    t2 = n.cross(t1)
    ecken, gut = np.zeros((len(p), 3)), np.zeros(len(p), bool)
    for i in np.nonzero(np.linalg.norm(p, axis=1) < 1.25 * R)[0]:
        s = mitte + t1 * float(p[i, 0]) + t2 * float(p[i, 1]) + n * (0.7 * R)
        ort, nn, _, _ = bvh.ray_cast(s, -n, 1.5 * R)
        if ort is None or nn.dot(n) < 0.55:
            continue
        gut[i] = True
        ecken[i] = ort + (nn + n).normalized() * float(H[i])
    N = 2 * m + 1
    a = (np.arange(N - 1)[:, None] * N + np.arange(N - 1)[None]).ravel()
    F = np.concatenate([np.stack([a, a + 1, a + N + 1], 1), np.stack([a, a + N + 1, a + N], 1)])
    F = F[gut[F].all(1) & drin[F].any(1)]
    lang = np.max([np.linalg.norm(ecken[F[:, i]] - ecken[F[:, (i + 1) % 3]], axis=1) for i in range(3)], axis=0)
    F = F[lang < 3.6 * h]
    if len(F) < 40:
        return None
    nutzt, F = np.unique(F, return_inverse=True)
    F = F.reshape(-1, 3)
    P = ecken[nutzt]
    if np.dot(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]).sum(0), np.array(n)) < 0:
        F = F[:, ::-1]
    return P, F, art + 0.1 + 0.8 * np.clip(ton[nutzt], 0, 1), licht[nutzt]


def flechten(stein, saat, budget):
    rng = np.random.default_rng(saat)
    me = bpy.data.meshes["V_SM_" + stein]
    P = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", P)
    P = P.reshape(-1, 3)
    me.calc_loop_triangles()
    F = np.empty(len(me.loop_triangles) * 3, np.int32)
    me.loop_triangles.foreach_get("vertices", F)
    F = F.reshape(-1, 3)
    bvh = BVHTree.FromPolygons(P.tolist(), F.tolist())
    kreuz = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    fl = np.linalg.norm(kreuz, axis=1)
    N, M = kreuz / (fl[:, None] + 1e-12), P[F].mean(1)
    hoch = P[:, 2].max()
    gewicht = fl * np.clip(N[:, 2] + 0.35, 0, 1) * (M[:, 2] > 0.18 * hoch)
    baum = cKDTree(M)

    def richtung(c, r):
        nah = baum.query_ball_point(c, r)
        v = Vector((N[nah] * fl[nah, None]).sum(0)) if nah else Vector((0, 0, 1))
        return v.normalized()
    flaeche = gewicht.sum() * 0.5
    teile, da, zahl, versuche = [], [], 0, 0
    kolonie = [(M[rng.choice(len(M), p=gewicht / gewicht.sum())], int(rng.choice([0, 0, 0, 1, 1, 2, 2, 2, 3]))) for _ in range(int(np.clip(4 + flaeche * 0.6, 4, 11)))]
    while zahl < budget and versuche < 900:
        versuche += 1
        if rng.random() < 0.8:                                 # in Kolonien, dazwischen einzelne
            z, art = kolonie[int(rng.integers(len(kolonie)))]
            nah = baum.query_ball_point(z, 0.75)
            if rng.random() < 0.2:
                art = int(rng.integers(3))
        else:
            nah, art = [int(rng.choice(len(M), p=gewicht / gewicht.sum()))], int(rng.choice([0, 1, 2]))
        w = gewicht[nah]
        if w.sum() <= 0:
            continue
        c = M[nah[int(rng.choice(len(nah), p=w / w.sum()))]]
        lo, hi = ARTEN[art][4:]
        R = lo + (hi - lo) * rng.random() ** 2.2
        if any(np.linalg.norm(c - q) < 0.86 * (R + r) for q, r in da):
            continue
        n = richtung(c, max(0.10, 0.8 * R))
        erg = lager(rng, bvh, Vector(c.tolist()) , n, art, R, 0.0115 if R < 0.2 else 0.0135)
        if erg is None:
            continue
        da.append((c, R))
        teile.append(erg)
        zahl += len(erg[0])
    n, FF = 0, []
    for t in teile:
        FF.append(t[1] + n)
        n += len(t[0])
    P, F = np.concatenate([t[0] for t in teile]), np.concatenate(FF)
    u, licht = np.concatenate([t[2] for t in teile]), np.concatenate([t[3] for t in teile])
    me = sb.netz("flechten", P, F, np.stack([u, np.full(len(u), 0.5)], 1).astype(np.float32), licht)
    bb.schreiben("SM_Flechten_" + stein.split("_")[-1], me, "flechte")
    print("   %d Lager" % len(teile))


if __name__ == "__main__":
    nur = sys.argv[1:]
    bpy.ops.wm.open_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
    for i, stein in enumerate(["Fels_" + x for x in "ABCDEFGHIJKL"] + ["Stamm"]):
        if not nur or stein in nur:
            flechten(stein, 700 + i, 34000 if stein in ("Fels_A", "Fels_G", "Fels_E", "Fels_B") else 9000 if stein == "Stamm" else 13000)
    p = os.path.join(b.OUT, "deko.json")
    alles = json.load(open(p, encoding="utf-8"))
    alles.update(bb.fertig)
    json.dump(alles, open(p, "w", encoding="utf-8"), indent=1, sort_keys=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
