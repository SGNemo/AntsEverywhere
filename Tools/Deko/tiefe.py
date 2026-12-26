# -*- coding: utf-8 -*-
"""Echte Tiefe für die Deko: aus Blattkarten mit Maske werden Blätter mit Umriss, Dicke und Adern, aus glatten Steinen
welche mit Rissen und Narben, dazu Grasbüschel. Alles fest in die Form gerechnet: Nanite zeichnet viele Dreiecke billig,
voll deckende Formen sogar billiger als Masken. Benutzt von backen.py."""
import math
import os

import bpy
import numpy as np
from mathutils import Vector, noise
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
from PIL import Image, ImageFilter


def _lesen(me):
    """Dreiecke mit eigenem Punkt je UV-Naht: (Punkte, UV, Dreiecke)."""
    me.calc_loop_triangles()
    n = len(me.loop_triangles)
    tl, lv = np.empty(n * 3, np.int32), np.empty(len(me.loops), np.int32)
    me.loop_triangles.foreach_get("loops", tl)
    me.loops.foreach_get("vertex_index", lv)
    uv = np.empty(len(me.loops) * 2, np.float32)
    me.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2).astype(np.float64)
    co = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3).astype(np.float64)
    key = np.c_[lv[tl], np.round(uv[tl] * 65536).astype(np.int64)]
    _, erst, wo = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return co[lv[tl]][erst], uv[tl][erst], wo.reshape(-1, 3)


def _orte(P):
    """Punkte an derselben Stelle (UV-Nähte) bekommen dieselbe Nummer."""
    _, wo = np.unique(np.round(P * 20000).astype(np.int64), axis=0, return_inverse=True)
    return wo.ravel()


def _normalen(P, F):
    wo = _orte(P)
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    N = np.zeros((wo.max() + 1, 3))
    for k in range(3):
        np.add.at(N, wo[F[:, k]], fn)
    N /= np.maximum(np.linalg.norm(N, axis=1), 1e-12)[:, None]
    return N[wo]


def _teilen(P, UV, F):
    """Jedes Dreieck in vier; neue Punkte folgen der Wölbung (Phong), sonst bliebe die Form kantig."""
    N = _normalen(P, F)
    e = np.sort(np.concatenate((F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]])), axis=1)
    ed, wo = np.unique(e, axis=0, return_inverse=True)
    wo = wo.reshape(3, -1) + len(P)
    a, b = ed[:, 0], ed[:, 1]
    m = 0.5 * (P[a] + P[b])
    pa = m - N[a] * np.einsum("ij,ij->i", m - P[a], N[a])[:, None]
    pb = m - N[b] * np.einsum("ij,ij->i", m - P[b], N[b])[:, None]
    m = m + 0.65 * (0.5 * (pa + pb) - m)
    ab, bc, ca = wo
    return (np.r_[P, m], np.r_[UV, 0.5 * (UV[a] + UV[b])],
            np.r_[np.c_[F[:, 0], ab, ca], np.c_[ab, F[:, 1], bc], np.c_[ca, bc, F[:, 2]], np.c_[ab, bc, ca]])


def _bild(A, UV):
    """Bild (Zeile 0 oben) an UV-Stellen, weich."""
    h, w = A.shape[:2]
    x, y = (UV[:, 0] % 1.0) * w - 0.5, (1.0 - UV[:, 1] % 1.0) * h - 0.5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    g = lambda yy, xx: A[yy % h, xx % w]
    return (g(y0, x0) * (1 - fx) + g(y0, x0 + 1) * fx) * (1 - fy) + (g(y0 + 1, x0) * (1 - fx) + g(y0 + 1, x0 + 1) * fx) * fy


def _schneiden(P, UV, F, a):
    """Alles mit a < 0,5 abschneiden, genau an der Linie."""
    innen = a > 0.5
    z = innen[F].sum(1)
    neu, NP, NUV, NF = {}, [], [], [F[z == 3]]
    n0 = len(P)

    def auf(i, j):
        k = (i, j) if i < j else (j, i)
        if k not in neu:
            t = float(np.clip((0.5 - a[k[0]]) / (a[k[1]] - a[k[0]]), 0.02, 0.98))
            neu[k] = n0 + len(NP)
            NP.append(P[k[0]] * (1 - t) + P[k[1]] * t)
            NUV.append(UV[k[0]] * (1 - t) + UV[k[1]] * t)
        return neu[k]
    extra = []
    for tri in F[(z == 1) | (z == 2)]:
        poly = []
        for k in range(3):
            i, j = int(tri[k]), int(tri[(k + 1) % 3])
            if innen[i]:
                poly.append(i)
            if innen[i] != innen[j]:
                poly.append(auf(i, j))
        extra += [(poly[0], poly[k], poly[k + 1]) for k in range(1, len(poly) - 1)]
    if extra:
        NF.append(np.array(extra))
        P, UV = np.r_[P, np.array(NP)], np.r_[UV, np.array(NUV)]
    F = np.concatenate(NF)
    auf_, wo = np.unique(F, return_inverse=True)
    return P[auf_], UV[auf_], wo.reshape(-1, 3)


def _rand_glatt(P, UV, F, runden=8):
    """Umriss glätten: Die Maske ist hart gestuft, ein Halm bekam davon Sägezähne. Abwechselnd nach innen und außen (Taubin),
    die Breite bleibt so erhalten. Spitzen und Nähte bleiben liegen."""
    k = np.concatenate((F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]))
    _, inv, cnt = np.unique(np.sort(k, axis=1), axis=0, return_inverse=True, return_counts=True)
    r = k[cnt[inv.ravel()] == 1]
    nb = [[] for _ in range(len(P))]
    for a, c in r:
        nb[a].append(c)
        nb[c].append(a)
    i = np.array([j for j, x in enumerate(nb) if len(x) == 2], int)
    if not len(i):
        return P, UV
    n = np.array([nb[j] for j in i])
    d1, d2 = P[n[:, 0]] - P[i], P[i] - P[n[:, 1]]
    c = np.einsum("ij,ij->i", d1, d2) / np.maximum(np.linalg.norm(d1, axis=1) * np.linalg.norm(d2, axis=1), 1e-12)
    i, n = i[c > 0.2], n[c > 0.2]
    Q = np.c_[P, UV]
    for _ in range(runden):
        for l in (0.55, -0.57):
            Q[i] += l * (0.5 * (Q[n[:, 0]] + Q[n[:, 1]]) - Q[i])
    return Q[:, :3], Q[:, 3:]


def _halme(P, UV, F, tief=0.34, breit=0.038):
    """Halme der Scans sind Streifen aus wenigen Stücken und knicken eckig ab. Jeder Halm wird neu aufgebaut: glatte Mittellinie,
    glatt zulaufende Breite, Mittelrippe und hochgezogene Ränder (Rinne) in gleichmäßigen Stücken. Lage längs des Halms = lange
    Achse seines Streifens im Foto, das Foto bleibt an seinem Platz. Gibt auch die Lage quer (-1 bis 1) und längs (0 Fuß, 1 Spitze) je Punkt."""
    ft = _teile(P, F)

    def linie(t, X, g, orte, h):                 # örtliche Geraden: verkürzt die Enden nicht
        w = np.exp(-0.5 * ((orte[:, None] - t[None]) / h) ** 2) * g[None] + 1e-9
        s0, s1, s2 = w.sum(1), (w * t).sum(1), (w * t * t).sum(1)
        a0, a1 = w @ X, (w * t) @ X
        k = np.maximum(s0 * s2 - s1 * s1, 1e-12)
        m = (s0[:, None] * a1 - s1[:, None] * a0) / k[:, None]
        return (a0 - m * s1[:, None]) / s0[:, None] + m * orte[:, None]
    NP, NUV, NF, NQ, NL, n0 = [], [], [], [], [], 0
    zuf, hoch = np.random.default_rng(len(P)), max(float(P[:, 2].max()), 1e-6)

    def dazu(p, uv, f, q, l=None):
        nonlocal n0
        NP.append(p), NUV.append(uv), NF.append(f + n0), NQ.append(q), NL.append(np.clip(p[:, 2] / hoch, 0, 1) if l is None else l)
        n0 += len(p)
    neu, HB = 0, []
    fuss = np.r_[np.median(P[P[:, 2] <= np.percentile(P[:, 2], 8)][:, :2], axis=0), 0.0]
    for i in np.unique(ft):
        f = F[ft == i]
        o, wo = np.unique(f, return_inverse=True)
        p, uv, f = P[o], UV[o], wo.reshape(-1, 3)
        mitte = uv.mean(0)
        wert, achse = np.linalg.eigh((uv - mitte).T @ (uv - mitte))
        if len(o) < 12 or wert[1] < 3.5 * max(wert[0], 1e-12):       # kein schmaler Streifen
            dazu(p, uv, f, np.zeros(len(o)))
            continue
        t, q = (uv - mitte) @ achse[:, 1], (uv - mitte) @ achse[:, 0]
        t0, tl = t.min(), max(np.ptp(t), 1e-9)
        t = (t - t0) / tl
        grob = np.linspace(0, 1, 33)
        # Ränder im Foto: je Stück der äußerste Punkt, dann geglättet
        kan = []
        for vz in (-1, 1):
            r = np.array([np.max(vz * q[np.abs(t - g) < 0.035], initial=-np.inf) for g in grob])
            da = np.isfinite(r)
            kan.append(vz * np.interp(grob, grob[da], r[da]))
        glatt = lambda x, h: linie(grob, x[:, None], np.ones(33), grob, h)[:, 0]
        qm, qh = glatt(0.5 * (kan[0] + kan[1]), 0.05), np.maximum(glatt(0.5 * (kan[1] - kan[0]), 0.06), 1e-6)
        lang = float(np.linalg.norm(np.diff(linie(t, p, np.ones(len(t)), grob, 0.03), axis=0), axis=1).sum())
        n = int(np.clip(lang / 0.045 * (1.0 + 1.6 * min(float(np.max(qh)) * lang / tl / 0.10, 1.0)), 14, 128))    # breite Halme feiner: ihre Silhouette knickt sonst sichtbar
        orte = np.linspace(0, 1, n)
        rel = (q - np.interp(t, grob, qm)) / np.interp(t, grob, qh)
        C = linie(t, p, np.ones(len(t)), orte, 0.13)
        # Richtung quer: Steigung der Punkte über rel, längs geglättet
        d = p - np.stack([np.interp(t, orte, C[:, k]) for k in range(3)], 1)
        W = linie(t, d * rel[:, None], np.ones(len(t)), orte, 0.09) / np.maximum(linie(t, (rel * rel)[:, None], np.ones(len(t)), orte, 0.09), 1e-3)
        T = np.gradient(C, axis=0)
        T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
        W -= T * np.einsum("ij,ij->i", W, T)[:, None]
        rest = np.linalg.norm(d - rel[:, None] * np.stack([np.interp(t, orte, W[:, k]) for k in range(3)], 1), axis=1)
        if np.median(rest) > 0.10 * lang:                            # verzweigt oder mehrere Halme in einem Streifen
            dazu(p, uv, f, np.zeros(len(o)))
            continue
        # Spitze = Ende weiter weg vom Fuß der Pflanze (nicht das höhere: überhängende Halme enden unten), läuft lang und spitz zu
        oben = orte if np.linalg.norm(C[-1] - fuss) >= np.linalg.norm(C[0] - fuss) else 1 - orte
        schmal = np.clip((1 - oben) / 0.62, 0.02, 1) ** 0.72 * (0.80 + 0.20 * np.clip(oben / 0.25, 0, 1))
        breite = np.linalg.norm(W, axis=1)
        # Breite aus dem Foto (gleicher Maßstab längs und quer), die Punkte selbst streuen zu sehr
        echt = np.interp(orte, grob, qh) * lang / tl
        soll = linie(orte, np.minimum(echt, breit)[:, None], np.ones(n), orte, 0.12)[:, 0].clip(0.004) * schmal
        wellen = lambda f: np.sin(orte * f + zuf.uniform(0, 6.3))
        soll = soll * (1 + 0.07 * wellen(zuf.uniform(6, 11)) + 0.05 * wellen(zuf.uniform(17, 29)))    # kein Halm ist überall gleich breit
        W = W / np.maximum(breite, 1e-9)[:, None]
        for _ in range(3):                                           # Drehung längs beruhigen
            W[1:-1] = 0.5 * W[1:-1] + 0.25 * (W[:-2] + W[2:])
        W /= np.maximum(np.linalg.norm(W, axis=1, keepdims=True), 1e-9)
        dreh = (zuf.uniform(-0.7, 0.7) * oben ** 1.5 + 0.10 * wellen(9.0))[:, None]                    # leicht in sich verdreht
        W = W * np.cos(dreh) + np.cross(T, W) * np.sin(dreh)
        Z = np.cross(T, W)
        Z *= 1.0 if (Z[:, 2] * breite).sum() >= 0 else -1.0          # Rinne nach oben offen
        # Quer nur so viele Stücke wie nötig: Mit acht zog Nanite beim Vereinfachen jede zweite Randecke nach innen und blies den Rest
        # wieder auf (Preserve Area), im Spiel hatten die Halme davon Sägezähne
        quer = 4 if soll.max() > 0.018 else 2
        r = np.linspace(-1, 1, quer + 1)
        R = np.tile(r, (n, 1))
        if soll.max() > 0.018:                                       # angefressene Ränder, etwa an jedem dritten Halm
            for _ in range(zuf.poisson(0.45)):
                seite, wo_, tiefe_, weit_ = zuf.choice((-1, 1)), zuf.uniform(0.25, 0.85), zuf.uniform(0.25, 0.75), zuf.uniform(0.6, 1.7) / n
                grenze = 1 - tiefe_ * np.clip(1.4 - np.abs(orte - wo_) / weit_, 0, 1)[:, None]
                R = np.where(R * seite > 0, seite * np.minimum(np.abs(R), grenze), R)
        kiel = tief * 2 * (np.abs(R) ** 1.3 - 0.45)                  # Mittelrippe unten
        X = C[:, None] + soll[:, None, None] * (R[..., None] * W[:, None] * math.sqrt(1 - tief * tief) + kiel[..., None] * Z[:, None])
        gm, gh = np.interp(orte, grob, qm), np.interp(orte, grob, qh)
        U = mitte + (t0 + tl * (0.01 + 0.98 * orte))[:, None, None] * achse[:, 1] + (gm[:, None] + 0.88 * R * gh[:, None])[..., None] * achse[:, 0]
        ii = (np.arange(n - 1)[:, None] * (quer + 1) + np.arange(quer)[None]).ravel()
        g = np.r_[np.c_[ii, ii + 1, ii + quer + 2], np.c_[ii, ii + quer + 2, ii + quer + 1]]
        dazu(X.reshape(-1, 3), U.reshape(-1, 2), g, R.ravel(), np.repeat(oben, quer + 1))
        neu += 1
        HB.append(soll.max())
    print("    halbe Breite", np.round(np.percentile(HB, [10, 50, 90]), 3) if HB else "")
    print("    Halme neu aufgebaut: %d von %d Teilen" % (neu, len(np.unique(ft))))
    return np.concatenate(NP), np.concatenate(NUV), np.concatenate(NF), np.concatenate(NQ), np.concatenate(NL)


def _teile(P, F):
    """Zusammenhängende Teile: Nummer je Dreieck."""
    wo = _orte(P)
    teil = np.arange(wo.max() + 1)
    while True:
        alt = teil.copy()
        m = teil[wo[F]].min(1)
        for k in range(3):
            np.minimum.at(teil, wo[F[:, k]], m)
        teil = teil[teil]
        if (teil == alt).all():
            return teil[wo[F[:, 0]]]


def _ohne_flocken(P, UV, F, hoch):
    """Kleine Teile, die nach dem Schneiden frei in der Luft hängen (ihr Stiel war dünner als die Maske), fallen weg."""
    ft = _teile(P, F)
    ids = np.unique(ft)
    orte = [np.unique(F[ft == i]) for i in ids]
    gross = [np.ptp(P[o], axis=0).max() > 0.22 * hoch for o in orte]
    fest = np.concatenate([o for o, g in zip(orte, gross) if g])
    kd = KDTree(len(fest))
    for j, o in enumerate(fest):
        kd.insert(P[o], j)
    kd.balance()
    gut = [i for i, o, g in zip(ids, orte, gross) if g or P[o, 2].min() < 0.03 * hoch or min(kd.find(P[j])[2] for j in o) < 0.012]
    F = F[np.isin(ft, gut)]
    auf, wo = np.unique(F, return_inverse=True)
    return P[auf], UV[auf], wo.reshape(-1, 3)


def _hoehe(nor):
    """Höhe aus dem Normalenbild (in Bildpunkten), ohne die groben Wellen: Adern und Falten."""
    n = nor.astype(np.float64) / 127.5 - 1.0
    nz = np.maximum(n[..., 2], 0.25)
    p, q = -n[..., 0] / nz, n[..., 1] / nz             # OpenGL: grün zeigt nach oben
    h, w = p.shape
    fx, fy = np.meshgrid(2 * np.pi * np.fft.fftfreq(w), 2 * np.pi * np.fft.fftfreq(h))
    d = fx * fx + fy * fy
    d[0, 0] = 1
    H = (-1j * fx * np.fft.fft2(p) - 1j * fy * np.fft.fft2(q)) / d
    H[0, 0] = 0
    H *= 1 - np.exp(-d / (2 * (2 * np.pi * 10 / w) ** 2))
    return np.real(np.fft.ifft2(H))


def _himmel(P, N, F, strahlen, weit, los):
    """Anteil des freien Himmels je Punkt."""
    baum = BVHTree.FromPolygons([tuple(p) for p in P], [tuple(int(i) for i in f) for f in F])
    r = []
    for k in range(strahlen):
        z, w = (k + 0.5) / strahlen, k * 2.39996
        r.append(Vector((math.sqrt(1 - z * z) * math.cos(w), math.sqrt(1 - z * z) * math.sin(w), z)))
    aus = np.empty(len(P))
    for i in range(len(P)):
        n, p = Vector(N[i]), Vector(P[i]) + Vector(N[i]) * los
        frei = ges = 0.0
        for s in r:
            c = s.dot(n)
            if c <= 0.03:
                continue
            ges += c
            if baum.ray_cast(p, s, weit)[0] is None:
                frei += c
        aus[i] = frei / ges if ges > 0 else 0.35
    return aus


def _mesh(name, P, F, UV=None, farbe=None, attribut="Licht"):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(p) for p in P], [], [tuple(int(i) for i in f) for f in F])
    if UV is not None:
        idx = np.empty(len(me.loops), np.int32)
        me.loops.foreach_get("vertex_index", idx)
        me.uv_layers.new(name="UVMap").data.foreach_set("uv", UV[idx].astype(np.float32).ravel())
    if farbe is not None:
        c = me.color_attributes.new(attribut, "FLOAT_COLOR", "POINT")
        c.data.foreach_set("color", (farbe if farbe.shape[1] == 4 else np.c_[farbe, np.ones(len(P))]).astype(np.float32).ravel())
        me.color_attributes.active_color = c
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.update()
    return me


def echtes_blatt(me, alpha, normal, stufen, dicke, relief=1.0, starr=False, fein=None, rund=0):
    """Blattkarte -> Form. alpha, normal: Bilder (Arrays). Eckenfarbe: R = Licht zwischen den Blättern, G = wie stark die
    Stelle flattert (0 am Stängel), B = wie weit sie sich mit der ganzen Pflanze biegt (0 am Boden). starr: Stängel
    bleibt stehen (Läuse und Ameisen sitzen darauf), nur die Blätter bewegen sich. fein(UV) -> wahr: diese Stellen zweimal
    öfter teilen (Blüten: ihre schmalen Zungen gingen sonst verloren). rund: so oft glätten, sonst bleiben die Knicke der groben Karte."""
    P, UV, F = _lesen(me)
    # Stängel (Röhren) erkennen: ihre Flächen zeigen in alle Richtungen
    wo = _orte(P)
    teil = np.arange(wo.max() + 1)
    while True:
        m = teil[wo[F]].min(1)
        alt = teil.copy()
        for k in range(3):
            np.minimum.at(teil, wo[F[:, k]], m)
        teil = teil[teil]
        if (teil == alt).all():
            break
    ft = teil[wo[F[:, 0]]]
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    summe, flaeche = np.zeros((len(teil), 3)), np.zeros(len(teil))
    np.add.at(summe, ft, fn)
    np.add.at(flaeche, ft, np.linalg.norm(fn, axis=1))
    rohr = np.linalg.norm(summe, axis=1) / np.maximum(flaeche, 1e-12) < 0.3
    RP, RUV, RF = P, UV, F[rohr[ft]]
    BP, BUV, BF = P, UV, F[~rohr[ft]]
    for _ in range(stufen):
        BP, BUV, BF = _teilen(BP, BUV, BF)
    if rund:
        wo_ = _orte(BP)
        K = np.unique(np.sort(np.r_[wo_[BF[:, :2]], wo_[BF[:, 1:]], wo_[BF[:, ::2]]], 1), axis=0)
        K = K[K[:, 0] != K[:, 1]]
        K = np.r_[K, K[:, ::-1]]
        zahl_, X = np.maximum(np.bincount(K[:, 0], minlength=wo_.max() + 1), 1)[:, None], np.zeros((wo_.max() + 1, 3))
        X[wo_] = BP
        for schritt in range(2 * rund):                  # abwechselnd vor und zurück (Taubin), dann schrumpft nichts
            mittel = np.stack([np.bincount(K[:, 0], X[K[:, 1], q], minlength=len(X)) for q in range(3)], -1) / zahl_
            X = X + (0.55 if schritt % 2 == 0 else -0.56) * (mittel - X)
        BP = X[wo_]
    if fein is not None:
        w = fein(BUV[BF].mean(1))
        XP, XUV, XF = BP, BUV, BF[w]
        for _ in range(2):
            XP, XUV, XF = _teilen(XP, XUV, XF)
        BF = np.r_[BF[~w], XF + len(BP)]
        BP, BUV = np.r_[BP, XP], np.r_[BUV, XUV]
    if len(RF):
        RP, RUV, RF = _teilen(RP, RUV, RF)
    BP, BUV, BF = _schneiden(BP, BUV, BF, _bild(alpha, BUV))
    N = _normalen(BP, BF)
    u, v = BUV[BF[:, 1]] - BUV[BF[:, 0]], BUV[BF[:, 2]] - BUV[BF[:, 0]]
    duv = np.abs(u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]).sum()
    d3 = np.linalg.norm(np.cross(BP[BF[:, 1]] - BP[BF[:, 0]], BP[BF[:, 2]] - BP[BF[:, 0]]), axis=1).sum()
    cm = math.sqrt(d3 / max(duv, 1e-9)) / normal.shape[1]
    H = np.clip(_bild(_hoehe(normal), BUV) * cm * relief, -2.5 * dicke, 2.5 * dicke)
    weich = np.asarray(Image.fromarray((alpha * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(alpha.shape[1] / 170)), np.float64) / 255
    t = 0.5 * dicke * np.clip((_bild(weich, BUV) - 0.45) * 2.2, 0.25, 1)
    # Nähte: gleiche Stelle, gleicher Versatz
    wo = _orte(BP)
    zahl = np.bincount(wo)
    H, t = (np.bincount(wo, H) / zahl)[wo], (np.bincount(wo, t) / zahl)[wo]
    n = len(BP)
    kanten = np.concatenate((BF[:, [0, 1]], BF[:, [1, 2]], BF[:, [2, 0]]))
    k = np.sort(wo[kanten], axis=1)
    _, inv, cnt = np.unique(k, axis=0, return_inverse=True, return_counts=True)
    rand = kanten[cnt[inv.ravel()] == 1]
    P2 = np.r_[BP + N * (H + t)[:, None], BP + N * (H - t)[:, None]]
    F2 = np.r_[BF, BF[:, ::-1] + n, np.c_[rand[:, 1], rand[:, 0], rand[:, 0] + n], np.c_[rand[:, 1], rand[:, 0] + n, rand[:, 1] + n]]
    N2, UV2 = np.r_[N, -N], np.r_[BUV, BUV]
    if len(RF):
        auf, w2 = np.unique(RF, return_inverse=True)
        F2 = np.r_[F2, w2.reshape(-1, 3) + len(P2)]
        P2, UV2, N2 = np.r_[P2, RP[auf]], np.r_[UV2, RUV[auf]], np.r_[N2, _normalen(RP, RF)[auf]]
    hoch = float(P2[:, 2].max())
    if len(RF) and not starr:
        kd = KDTree(len(auf))
        for i, p in enumerate(RP[auf]):
            kd.insert(p, i)
        kd.balance()
        weg = np.array([kd.find(p)[2] for p in P2])
    else:
        weg = np.maximum(np.hypot(P2[:, 0], P2[:, 1]) - (0.14 if starr else 0.0), 0.0)
    flattern = np.clip(weg / (0.32 * hoch), 0, 1) ** 1.2
    biegen = np.zeros(len(P2)) if starr else np.clip(P2[:, 2] / hoch, 0, 1) ** 1.6
    licht = _himmel(P2, N2, F2, 12, 0.6 * hoch, 0.004)
    # innerhalb einer Fläche glätten, sonst körnig
    for _ in range(2):
        s, z = np.zeros(len(P2)), np.zeros(len(P2))
        for a in range(3):
            np.add.at(s, F2[:, a], licht[F2].mean(1))
            np.add.at(z, F2[:, a], 1)
        licht = np.where(z > 0, s / np.maximum(z, 1), licht)
    return _mesh("blatt", P2, F2, UV2, np.c_[0.12 + 0.88 * licht, flattern, biegen])


def _dreiseitig(A, P, N):
    w = np.abs(N) ** 5
    w /= w.sum(1)[:, None]
    return _bild(A, P[:, [1, 2]]) * w[:, 0] + _bild(A, P[:, [0, 2]]) * w[:, 1] + _bild(A, P[:, [0, 1]]) * w[:, 2]


def hoehenbild(pfad):
    A = np.asarray(Image.open(pfad).convert("L").resize((1024, 1024), Image.LANCZOS), np.float64)
    return (A - A.mean()) / A.std()


def _glatte_richtung(P, N, F, runden=12):
    """Normalen über die Nachbarn mitteln: Kleine umgeklappte Dreiecke des Scans reißen beim Verschieben sonst schwarze Löcher auf."""
    wo, art = np.unique(np.round(P / 1e-4).astype(np.int64), axis=0, return_inverse=True)
    art, k = art.ravel(), len(wo)
    G = art[F]
    M = np.stack([np.bincount(art, N[:, i], k) for i in range(3)], 1)
    for _ in range(runden):
        S = M * 0.5
        for a, z in ((0, 1), (1, 2), (2, 0), (1, 0), (2, 1), (0, 2)):
            for i in range(3):
                S[:, i] += np.bincount(G[:, a], M[G[:, z], i], k)
        M = S / np.maximum(np.linalg.norm(S, axis=1), 1e-9)[:, None]
    return M[art]


def fels(me, hoehen, kachel, dreiecke, tief=0.03, seed=0.0, risse=1.0, korn=0.0):
    """Glatter Scan -> Stein mit Rissen, Stufen und Narben. tief = Maß des Reliefs in cm; nach außen höchstens 0,6 davon,
    die Füße der Ameisen bleiben so auf der gerechneten Form. korn = raue Verwitterung, Kanten und Risse von 1 bis 10 mm Größe. Attribut "Spalt": 0 in Rissen, 1 frei."""
    if me.uv_layers:
        P, UV, F = _lesen(me)
    else:
        P = np.empty(len(me.vertices) * 3, np.float32)
        me.vertices.foreach_get("co", P)
        P = P.reshape(-1, 3).astype(np.float64)
        me.calc_loop_triangles()
        F = np.empty(len(me.loop_triangles) * 3, np.int32)
        me.loop_triangles.foreach_get("vertices", F)
        F = F.reshape(-1, 3)
        UV = np.zeros((len(P), 2))
    while len(F) * 2.2 < dreiecke:
        P, UV, F = _teilen(P, UV, F)
    N = _normalen(P, F)
    q = P / kachel
    h1, h2 = _dreiseitig(hoehen, q + seed, N), _dreiseitig(hoehen, q * 3.7 + 0.31 + seed, N)
    g = 1.0 / float(np.ptp(P, axis=0).max())
    riss, stufe = np.empty(len(P)), np.empty(len(P))
    for i, p in enumerate(P):
        v = Vector(p) * g + Vector((seed * 3.1, seed * 7.7, 1.3))
        w = v + 0.16 * noise.noise_vector(v * 3.0) + 0.035 * noise.noise_vector(v * 14.0)
        a = abs(noise.noise(w * 2.1)) / 0.020
        b = abs(noise.noise(w * 5.3 + Vector((5, 1, 9)))) / 0.030
        wo_ = max(0.0, noise.noise(v * 1.7 + Vector((3, 8, 2))) * 2.2 + 0.25)    # nur stellenweise zerklüftet
        riss[i] = max(math.exp(-a * a), 0.55 * math.exp(-b * b) * min(1.0, wo_))
        s = w.z * 7.0 + 1.4 * noise.noise(w * 2.6)                               # schräge Schichten mit scharfer Kante
        stufe[i] = ((s - math.floor(s)) ** 5 - 0.17) * min(1.0, wo_ * 1.4)
    d = 0.42 * np.clip(h1, -2.5, 2) + 0.16 * np.clip(h2, -2.5, 2) - 0.7 * stufe * risse - 2.0 * riss * risse
    if korn:                                     # echtes Felsrelief mit Kanten und Rissen in zwei Größen, keine runden Wellen
        N = _glatte_richtung(P, N, F, 4)
        h1, h3 = _dreiseitig(hoehen, q + seed, N), _dreiseitig(hoehen, q * 2.6 + 0.77 + seed, N)
        d = korn * (0.75 * np.clip(h1, -3, 1.6) + 0.45 * np.clip(h3, -3, 1.6)) - 0.5 * stufe * risse - 1.2 * riss * risse - 0.4
    d = np.clip(d, -4.0 if korn else -2.6, 1.0 if korn else 0.6)
    P2 = P + (_glatte_richtung(P, N, F) if korn else N) * (d * tief)[:, None]
    N2 = _normalen(P2, F)
    licht = _himmel(P2, N2, F, 14, 0.5 / g, 0.002)
    nah = np.clip(1.0 + (0.18 if korn else 0.30) * d, 0.25, 1.0)
    out = _mesh("fels", P2, F, UV)
    out.normals_split_custom_set_from_vertices(N2.tolist())
    out.attributes.new("Spalt", "FLOAT", "POINT").data.foreach_set("value", (np.clip(0.25 + 0.85 * licht, 0, 1) * nah).astype(np.float32))
    return out


def gras(seed, halme=22, hoch=2.6):
    """Büschel feiner Halme: gekielt, überhängend, einzelne trocken. Aufbau und Eckenfarbe wie die Blättchen im Moos
    (R = Licht, G = Farbton, B = braun); UV = (quer, längs)."""
    r = np.random.default_rng(seed)
    P, F, UV, C = [], [], [], []
    stufen = 22
    for i in range(halme):
        w, ab = r.uniform(0, 2 * math.pi), 0.16 * math.sqrt(r.random())
        p = np.array((ab * math.cos(w), ab * math.sin(w), -0.12))
        kurs = w + r.normal(0, 0.8)
        aus = np.array((math.cos(kurs), math.sin(kurs), 0.0))
        l = hoch * (0.35 + 0.75 * r.random() ** 0.8)
        neig, haeng = r.uniform(0.04, 0.35), r.uniform(0.3, 1.9) * l / hoch
        breit = r.uniform(0.028, 0.050) * (0.6 + 0.4 * l / hoch)
        dreh, ton = r.uniform(-0.9, 0.9), r.random()
        welk = 1.0 if r.random() < 0.10 else 0.0
        n0 = len(P)
        for k in range(stufen + 1):
            t = k / stufen
            b = neig + haeng * t ** 1.8
            achse = np.array((0, 0, 1.0)) * math.cos(b) + aus * math.sin(b)
            if k:
                p = p + achse * l / stufen
            quer = np.cross(achse, aus)
            quer /= np.linalg.norm(quer)
            oben = np.cross(quer, achse)
            z = dreh * t
            quer, oben = quer * math.cos(z) + oben * math.sin(z), oben * math.cos(z) - quer * math.sin(z)
            halb = 0.5 * breit * min(1.0, 0.55 + 2.2 * t) * (1 - t ** 2.6) ** 0.8 + 0.0006
            braun = max(welk, min(1.0, max(0.0, (t - r.uniform(0.86, 1.0)) * 9)) if k == stufen or t > 0.85 else 0.0, 0.8 * max(0.0, 1 - t * 9))
            for q, u, heb in ((-1, 0.0, 0.0), (-0.5, 0.25, 0.30), (0, 0.5, 0.42), (0.5, 0.75, 0.30), (1, 1.0, 0.0)):
                P.append(p + quer * halb * q - oben * halb * heb)
                UV.append((u, t))
                C.append((min(1.0, 0.25 + 1.3 * t), ton, braun))
        for k in range(stufen):
            for q in range(4):
                a = n0 + 5 * k + q
                F += [(a, a + 1, a + 6), (a, a + 6, a + 5)]
    return _mesh("gras", np.array(P), np.array(F), np.array(UV), np.array(C), "Moos")


def lies_blattbilder(ordner, groesse=2048):
    """(Maske 0..1, Normalen) eines Poly-Haven-Satzes."""
    d = os.path.join(ordner, "textures")
    nor = next(f for f in os.listdir(d) if "_nor_gl_" in f)
    n = np.asarray(Image.open(os.path.join(d, nor)).convert("RGB").resize((groesse, groesse), Image.LANCZOS))
    al = Image.open(os.path.join(ordner, "alpha.png"))
    a = np.asarray(al.convert("I" if al.mode.startswith("I") else "L"), np.float32)
    a = a / (65535.0 if a.max() > 255 else 255.0)
    a = np.asarray(Image.fromarray(a).resize((groesse, groesse), Image.BILINEAR), np.float64)
    return np.asarray(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), np.float64) / 255, n


def _rinde_gerade(P, UV, F, lang=1.35, dicht=2.2):
    """Die Rinde des Scans ist quer verzogen (waagrechte Runzeln). Hier läuft das Foto längs so weit, wie der Umfang es verlangt,
    und ist dazu etwas gestreckt: Borke reißt längs. dicht = Schuppen passend zur Größe des Bäumchens."""
    ft, UV = _teile(P, F), UV.copy()
    for i in np.unique(ft):
        o = np.unique(F[ft == i])
        u, v = UV[o, 0], UV[o, 1]
        ringe = np.unique(np.round(v, 3))
        if len(o) < 60 or len(ringe) < 4 or np.ptp(u) < 1e-3:
            continue
        orte = np.linspace(v.min(), v.max(), min(40, len(ringe)))
        w = np.exp(-0.5 * ((orte[:, None] - v[None]) / max(1.2 * (orte[1] - orte[0]), 1e-6)) ** 2) + 1e-12
        w /= w.sum(1)[:, None]
        mitte = w @ P[o]
        richtung = np.gradient(mitte, axis=0)
        richtung /= np.maximum(np.linalg.norm(richtung, axis=1), 1e-9)[:, None]
        ab = P[o][None] - mitte[:, None]
        ab -= np.einsum("ijk,ik->ij", ab, richtung)[..., None] * richtung[:, None]
        radius = np.maximum((w * np.linalg.norm(ab, axis=2)).sum(1), 1e-3)
        je_cm = np.ptp(u) / (2 * np.pi * radius) / lang
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(mitte, axis=0), axis=1) * 0.5 * (je_cm[1:] + je_cm[:-1]))]
        UV[o, 1] = (v.min() + np.interp(v, orte, s)) * dicht
        UV[o, 0] = u * dicht
    return UV


def pflanze(me, alpha=None, stufen=0, steif=1.0, gras=False, holz=0):
    """Scan einer Pflanze (Maß cm, Fuß im Ursprung) -> voll deckende Form: Umriss nach der Maske geschnitten, keine Dicke
    (Halme und Nadeln sind dünner als ein Bildpunkt). Stoffe bleiben getrennt (Nadeln, Rinde).
    Eckenfarbe wie echtes_blatt: R Licht, G Flattern (Gras: Lage längs im Quadrat, 1 = Spitze), B Biegung (1 = 8 cm hoher, biegsamer Halm), A Lage quer zum Halm (0,5 = Mittelrippe)."""
    P, UV, F = _lesen(me)
    stoff = np.empty(len(me.loop_triangles), np.int32)
    me.loop_triangles.foreach_get("material_index", stoff)
    adern = laengs = None
    if alpha is not None:
        for _ in range(1 if gras else stufen):
            P, UV, F = _teilen(P, UV, F)
        P, UV, F = _schneiden(P, UV, F, _bild(alpha, UV))
        if gras:
            P, UV = _rand_glatt(P, UV, F)
            P, UV, F = _ohne_flocken(P, UV, F, float(P[:, 2].max()))
            P, UV, F, adern, laengs = _halme(P, UV, F)
        stoff = np.zeros(len(F), np.int32)
    elif (stoff == 0).any() and stoff.max() > 0:      # Stamm und Äste des Scans sind fünfkantig: rund teilen
        HP, HUV, HF = P, UV, F[stoff == 0]
        for _ in range(holz):
            HP, HUV, HF = _teilen(HP, HUV, HF)
        HUV = _rinde_gerade(HP, HUV, HF)
        NF = F[stoff != 0]
        stoff = np.r_[np.zeros(len(HF), np.int32), stoff[stoff != 0]]
        F = np.r_[HF, NF + len(HP)]
        P, UV = np.r_[HP, P], np.r_[HUV, UV]
        auf, wo = np.unique(F, return_inverse=True)
        P, UV, F = P[auf], UV[auf], wo.reshape(-1, 3)
    hoch = float(P[:, 2].max())
    z = np.clip(P[:, 2] / hoch, 0, 1)
    flattern = z ** 2 if gras and laengs is None else laengs ** 2 if gras else np.clip(np.hypot(P[:, 0], P[:, 1]) / (0.35 * hoch), 0, 1) ** 1.3
    glatt = N = _normalen(P, F)
    N = np.where(N[:, 2:] < 0, -N, N)          # beide Seiten sichtbar: Licht von oben zählt
    licht = _himmel(P, N, F, 48 if gras else 10, 0.5 * hoch, 0.004)     # wenige Strahlen gäben Querstreifen auf den Halmen
    if gras:                                   # längs beruhigen: Licht je Ecke streut und gäbe Querbänder
        K = np.unique(np.sort(np.r_[F[:, :2], F[:, 1:], F[:, ::2]], 1), axis=0)
        K = np.r_[K, K[:, ::-1]]
        zahl = np.maximum(np.bincount(K[:, 0], minlength=len(P)), 1)
        for _ in range(8):
            licht = 0.4 * licht + 0.6 * np.bincount(K[:, 0], licht[K[:, 1]], minlength=len(P)) / zahl
    out = _mesh("pflanze", P, F, UV, np.c_[0.15 + 0.85 * licht, flattern, z ** 1.5 * min(1.0, hoch / 8.0) * steif, 1.0 if adern is None else 0.5 + 0.5 * adern])
    for _ in range(int(stoff.max()) + 1):        # ohne Plätze setzt Blender den Stoff auf 0 zurück
        out.materials.append(None)
    out.polygons.foreach_set("material_index", stoff)
    if holz:        # sonst harte Kante an der Naht der Rinde
        out.normals_split_custom_set_from_vertices(glatt.tolist())
    return out
