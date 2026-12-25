# -*- coding: utf-8 -*-
"""Felsstufe und Wasserfall des Bachs: python3 felsfall.py [BILD.png [vorn|nah|oben ...]]
Setzt die Felswand (Scan einer Klippe von Poly Haven, CC0) und rechnet, wie das Wasser wirklich darüber läuft: Eine Reihe Wasserpunkte startet in
der Quelle oben, haftet als Film am Fels, reißt an Kanten ab, fällt, schlägt auf und läuft weiter. Ihre Bahnen ergeben die Wasserhaut.
Ergebnis: out/bach/stufe.npz für bach_backen.py. Achsen: x rechts, y nach hinten, z oben, cm.
Nullpunkt: Spaltenmitte (175, 104), Höhe 0 = Wasserspiegel des Beckens. Platz im Glas: x bis 2,45, y bis 1,55."""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from scipy import ndimage as nd
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out", "bach")
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

exec(open(os.path.join(HERE, "felsfall_plan.py"), encoding="utf-8").read())
sys.path.insert(0, HERE)
import tiefe as T  # noqa: E402

bpy.ops.import_scene.gltf(filepath=os.path.join(HERE, "quellen", "rock_face_01", "rock_face_01.gltf"))
o = next(o for o in bpy.data.objects if o.type == "MESH")
ROH = o.data
ROH.transform(o.matrix_world)
bpy.data.objects.remove(o)
RELIEF = T.hoehenbild(os.path.join(HERE, "quellen", "rock_face_03", "textures", "rock_face_03_disp_2k.jpg"))


def wand(w, seed):
    me = ROH.copy()
    me.transform(Matrix.Translation(w["ort"]) @ Matrix.Rotation(math.radians(w["dreh"]), 4, "Z") @ Matrix.Diagonal((w["mass"][0] * (-1 if w["spiegeln"] else 1), *w["mass"][1:], 1)))
    if w["spiegeln"]:
        me.flip_normals()
    if "kasten" in w:                                                                     # in diesen Kasten einpassen (Rückseite und Seiten)
        q = np.empty(len(me.vertices) * 3, np.float32)
        me.vertices.foreach_get("co", q)
        q = q.reshape(-1, 3)
        k0, k1 = np.array(w["kasten"], float).T
        me.vertices.foreach_set("co", ((q - q.min(0)) / np.ptp(q, axis=0) * (k1 - k0) + k0).astype(np.float32).ravel())
        me.update()
    me = T.fels(me, RELIEF, 2.6, w["dreiecke"], .022, seed, .6, korn=1.0)
    fv, fuv, ff = T._lesen(me)
    spalt = np.empty(len(me.vertices), np.float32)
    me.attributes["Spalt"].data.foreach_get("value", spalt)
    co = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", co)
    spalt = spalt[cKDTree(co.reshape(-1, 3)).query(fv)[1]]
    # Platz im Glas, und die offenen Ränder des Scans nach hinten und unten schließen
    fv[:, 0], fv[:, 1] = np.minimum(fv[:, 0], 2.44), np.minimum(fv[:, 1], 1.52)
    _, art = np.unique(np.round(fv / 2e-4).astype(np.int64), axis=0, return_inverse=True)
    art = art.ravel()
    k = np.concatenate([ff[:, [0, 1]], ff[:, [1, 2]], ff[:, [2, 0]]])
    ka = np.sort(art[k], 1)
    _, erst, zahl = np.unique(ka[:, 0].astype(np.int64) * (art.max() + 1) + ka[:, 1], return_index=True, return_counts=True)
    rand = k[erst[zahl == 1]]
    rand = rand[art[rand[:, 0]] != art[rand[:, 1]]]
    rp = np.unique(rand)
    neu = np.full(len(fv), -1)
    neu[rp] = np.arange(len(rp)) + len(fv)
    r = Matrix.Rotation(math.radians(w["dreh"]), 3, "Z") @ Vector((0, 1, 0))               # hinten, von dieser Wand aus gesehen
    hint = fv[rp] + np.array(r) * (3.6 - fv[rp] @ np.array(r))[:, None] * .8
    if "kasten" in w:
        hint = fv[rp] + np.array(r) * ((fv @ np.array(r)).max() + .02 - fv[rp] @ np.array(r))[:, None]
    hint[:, 2] -= np.clip(1 - fv[rp, 2], 0, 1)
    hint[:, 0], hint[:, 1] = np.minimum(hint[:, 0], 2.43), np.minimum(hint[:, 1], 1.53)
    a, b = rand.T
    mitte = len(fv) + len(rp)
    ff = np.concatenate([ff, np.c_[b, a, neu[a]], np.c_[b, neu[a], neu[b]], np.c_[neu[b], neu[a], a * 0 + mitte]])
    fv = np.r_[fv, hint, [hint.mean(0)]]
    um = fuv[rp] + (np.median(fuv, 0) - fuv[rp]) * .35                                    # das Bild läuft an der Kante gespiegelt weiter statt als Streifen
    return fv, ff, np.r_[fuv, um, [[.5, .5]]], np.r_[spalt, spalt[rp] * .5, [.3]]


fv, ff, fuv, spalt = [], [], [], []
NUR_WASSER = "wasser" in sys.argv and not sys.argv.remove("wasser")      # Fels vom letzten Lauf behalten: Der Scan wird jedes Mal minimal anders verkleinert, und das Wasser läuft dann anders
for k, w in enumerate(WAND):
    if NUR_WASSER and k == 0:
        q = np.load(os.path.join(OUT, "wand0.npz"))
        ff.append(q["ff"]); fv.append(q["fv"]); fuv.append(q["fuv"]); spalt.append(q["spalt"])
        continue
    v, f, u, s = wand(w, 4.0 + 3 * k)
    print("  Wand %d x %.2f %.2f  y %.2f %.2f  z %.2f %.2f" % (k, *np.stack([v.min(0), v.max(0)], 1).ravel()))
    ff.append(f + sum(map(len, fv))); fv.append(v); fuv.append(u); spalt.append(s)
if not NUR_WASSER:
    np.savez(os.path.join(OUT, "wand0.npz"), fv=fv[0], ff=ff[0], fuv=fuv[0], spalt=spalt[0])
VORN = fv[0], ff[0]                                                                       # nur darüber läuft Wasser
fv[0] = fv[0].copy()
h = fv[0][:, 1] > .98
fv[0][h, 1], fv[0][h, 2] = .98, np.minimum(fv[0][h, 2], 2.40)                      # dahinter stehen die Rückwand und Erde
fv, ff, fuv, spalt = map(np.concatenate, (fv, ff, fuv, spalt))
print("Fels", len(ff), "Dreiecke, von", fv.min(0).round(2), "bis", fv.max(0).round(2))
BAUM = BVHTree.FromPolygons(VORN[0].tolist(), VORN[1].tolist())


if "hoehen" in sys.argv:
    for y in np.arange(1.4, -1.3, -.2):
        print("%5.1f " % y + " ".join("%5.2f" % (h[0].z if (h := BAUM.ray_cast(Vector((x, y, 9)), Vector((0, 0, -1))))[0] else -9) for x in np.arange(-3, 2.5, .3)))
    sys.exit()


def rinne(start, breite, n, haft=1.0, zug=1.0, seed=0):
    """Bahnen von n Wasserpunkten nebeneinander: Orte [n, Schritt], Luft (Abstand zum Fels), Wucht (frischer Aufprall)"""
    g, dt, film = 981.0, .0012, .03
    r = np.random.default_rng(seed)
    p = np.array(start, float) + np.linspace(-.5, .5, n)[:, None] * np.array([breite, 0, 0])
    for i in range(n):                                                                    # von oben auf den Fels legen
        h = BAUM.ray_cast(Vector(p[i]) + Vector((0, 0, .6)), Vector((0, 0, -1)), 3)
        if h[0] is not None:
            p[i] = np.array(h[0]) + np.array(h[1]) * film
    v = np.tile([0, -14., 0], (n, 1)) + r.normal(0, .3, (n, 3))
    ruhe = breite / max(1, n - 1)
    wucht, lebt = np.zeros(n), np.ones(n, bool)
    P, L, W, A = [p.copy()], [np.zeros(n)], [wucht.copy()], [lebt.copy()]
    for k in range(900):
        a = np.tile([0, 0, -g], (n, 1)).astype(float)
        # Oberflächenspannung: Nachbarn halten zusammen, der Rand zieht nach innen
        for s in (1, 2, 4):
            if n > s:
                d = p[s:] - p[:-s]
                l = np.linalg.norm(d, axis=1, keepdims=True) + 1e-9
                f = np.clip(l - ruhe * s * 1.25, 0, .3) / l * d * 9000 * zug / s
                a[:-s] += f
                a[s:] -= f
                f = np.clip(ruhe * s * .55 - l, 0, 1) / l * d * 26000 / s
                a[:-s] -= f
                a[s:] += f
                m = (v[s:] - v[:-s]) * 14 / s
                a[:-s] += m
                a[s:] -= m
        luft = np.zeros(n)
        for i in np.flatnonzero(lebt):
            ort, nor, _, d = BAUM.find_nearest(Vector(p[i]))
            nor = np.array(nor)
            d = float(np.dot(p[i] - np.array(ort), nor)) if d < .3 else d
            luft[i] = max(0, d - film)
            if d < film + .10 and d > film:
                a[i] -= nor * 2600 * haft * min(1, max(0, (nor[2] + .25) * 4))               # haftet am Fels, an der Unterseite tropft es ab
            if d < film + .02:
                a[i] -= v[i] * 11                                                          # Reibung im Film
        v = v + a * dt * lebt[:, None]
        v += r.normal(0, .5, (n, 3)) * lebt[:, None]
        q = p + v * dt * lebt[:, None]
        wucht *= math.exp(-dt / .060)
        for i in np.flatnonzero(lebt):
            ort, nor, _, d = BAUM.find_nearest(Vector(q[i]))
            nor, ort = np.array(nor), np.array(ort)
            s = float(np.dot(q[i] - ort, nor))
            if s < film:
                q[i] = ort + nor * film
                vn = float(np.dot(v[i], nor))
                if vn < 0:
                    v[i] -= nor * vn
                    if vn < -14:                                                         # Aufprall: wird langsamer und breiter
                        wucht[i] = max(wucht[i], min(1, -vn / 40))
                        v[i] += np.array([(i / max(1, n - 1) - .5) * -vn * .6, 0, 0])
        p = q
        lebt = lebt & (p[:, 2] > -.12)
        P.append(p.copy()); L.append(luft); W.append(wucht.copy()); A.append(lebt.copy())
        if not lebt.any():
            break
    P, L, W, A = (np.stack(x, 1) for x in (P, L, W, A))
    print("  Bahn", start, "Schritte", P.shape[1], "Ende", P[:, -1].mean(0).round(2), "am Ziel", int((~A[:, -1]).sum()), "von", n)
    return P, L, W, A


def haut(P, L, W, A, dick, u0, dt=.0012):
    """Netz aus den Bahnen. UV = (quer cm, Laufzeit s), Farbe = (Rand, Weiß, Fuß)"""
    n = len(A)
    # Alle Bahnen auf gleiche Höhenstufen bringen (etwas nach vorn gekippt, damit auch flache Stellen zählen) und dort nach der Seite sortieren.
    # Bahnen kreuzen sich, wo sie zusammenlaufen: unsortiert faltet sich die Haut zehnfach und wirkt körnig.
    q = np.maximum.accumulate(-P[..., 2] - .3 * P[..., 1], axis=1) + 1e-7 * np.arange(P.shape[1])
    ende = np.array([np.flatnonzero(a)[-1] for a in A])
    st = np.arange(np.sort(q[:, 0])[n // 3], np.max(q[np.arange(n), ende]), .02)
    def stufen(a):
        return np.stack([np.stack([np.interp(st, q[k, :ende[k] + 1], a[k, :ende[k] + 1, c]) for c in range(a.shape[2])], 1) for k in range(n)])
    lebt = np.stack([(st >= q[k, 0]) & (st <= q[k, ende[k]]) for k in range(n)])
    for k in range(n):                                                                    # wer zu langsam sickert, reißt vor dem Ende ab
        if P[k, ende[k], 2] > -.05:
            lebt[k] &= st < q[k, ende[k]] - .15
    zeit = np.broadcast_to(np.arange(P.shape[1]) * dt, A.shape)
    alle = stufen(np.concatenate([P, L[..., None], W[..., None], zeit[..., None]], 2))
    o = np.argsort(alle[..., 0], axis=0, kind="stable")
    alle, lebt = np.take_along_axis(alle, o[..., None], 0), np.take_along_axis(lebt, o, 0)
    alle[..., 5] = nd.gaussian_filter(np.median(alle[..., 5], axis=0), 3, mode="nearest")
    fein = 2                                                                              # quer feiner
    x = np.linspace(0, n - 1, (n - 1) * fein + 1)
    alle = nd.gaussian_filter(alle, (.8, 1, 0), mode="nearest")
    i = np.minimum(x.astype(int), n - 2); t = (x - i)[:, None, None]
    alle, lebt = alle[i] * (1 - t) + alle[i + 1] * t, lebt[np.round(x).astype(int)]
    P, L, W, t = alle[..., :3], alle[..., 3], alle[..., 4], alle[:1, :, 5]
    N, Z = lebt.shape
    P = nd.gaussian_filter(P, (4.5, 2.5, 0), mode="nearest")                                # keine Falten aus sich kreuzenden Bahnen
    du, dv = np.gradient(P, axis=0), np.gradient(P, axis=1)
    nor = np.cross(du, dv)
    nor /= np.linalg.norm(nor, axis=2, keepdims=True) + 1e-9
    vorn = np.array([0, -1, .6])
    nor *= -1 if np.median((nor * vorn).sum(2)) < 0 else 1                                  # ein Vorzeichen für die ganze Haut: je Punkt entschieden, springt sie, wo sie seitlich steht
    licht = nd.gaussian_filter(nor * np.where((nor * vorn).sum(2, keepdims=True) < 0, -1, 1), (6, 6, 0), mode="nearest") + .5 * vorn
    licht /= np.linalg.norm(licht, axis=2, keepdims=True) + 1e-9
    glatt = nd.gaussian_filter(nor, (4, 4, 0), mode="nearest")
    glatt /= np.linalg.norm(glatt, axis=2, keepdims=True) + 1e-9
    falte = (nor * glatt).sum(2) < .35                                                    # hier schlägt die Haut um
    nor = glatt
    breit = np.linalg.norm(du, axis=2)
    rand = np.minimum(np.cumsum(breit, 0), np.cumsum(breit[::-1], 0)[::-1])                  # cm bis zum Rand
    u = np.linspace(0, 1, N)[:, None]
    wulst = np.sqrt(np.clip(1 - (2 * u - 1) ** 2, 0, 1))
    # Strähnen: Die Haut ist quer gewellt, die Wellen wandern leicht
    U = u0 + (u - .5) * max(N * .012, float(np.percentile(breit.sum(0), 70)) * 1.3)            # so breit, wie die Haut unten ausläuft: feine Strähnen
    # wo die Bahnen zusammenlaufen, rücken die Strähnen nicht beliebig eng zusammen: sonst werden sie zu Fasern
    quer_cm = np.cumsum(breit, 0) - np.median(np.cumsum(breit, 0), axis=0)
    U = .10 * U + .90 * (u0 + nd.gaussian_filter1d(quer_cm, 14, axis=1, mode="nearest"))
    wel = np.sin(U * 41 + 2.2 * np.sin(t * 31)) * .5 + np.sin(U * 73 + 1.7 * np.sin(t * 47 + 1)) * .3
    P = P + nor * (dick * wulst * (1 + .55 * wel))[..., None]
    # einzelne Ausreißer auf den Durchschnitt der Nachbarn, sonst stehen Dornen ab
    for _ in range(2):
        mitte = np.stack([nd.median_filter(P[..., c], (7, 7), mode="nearest") for c in range(3)], 2)
        P = np.where(np.linalg.norm(P - mitte, axis=2, keepdims=True) > .025, mitte, P)
    schub = np.zeros((N, Z, 3))
    for i, j in np.argwhere(lebt & (L < .2)):                                               # nirgends im Fels: sonst flimmern beide Flächen ineinander
        ort, no, _, d = BAUM.find_nearest(Vector(P[i, j]))
        s_ = (Vector(P[i, j]) - ort).dot(no)
        if s_ < .014 and d < .12:
            schub[i, j] = np.array(no) * (.016 - s_)
    P = P + 1.3 * nd.gaussian_filter(schub, (1.2, 1.2, 0), mode="nearest")
    zelle = lebt[:-1, :-1] & lebt[1:, :-1] & lebt[1:, 1:] & lebt[:-1, 1:]
    ka = np.linalg.norm(np.diff(P, axis=0), axis=2)
    zelle &= ~(falte[:-1, :-1] | falte[1:, :-1] | falte[1:, 1:] | falte[:-1, 1:])
    zelle &= np.maximum(ka[:, :-1], ka[:, 1:]) < .11                                       # hier ist die Haut zerrissen
    ganz = nd.binary_closing(np.pad(zelle, 6), np.ones((7, 9)))[6:-6, 6:-6]                   # kleine Löcher mitten in der Haut schließen
    zelle = nd.binary_opening(zelle, np.ones((4, 6)))                                       # einzelne Zipfel weg, sie stehen von der Seite wie Dornen ab
    zelle |= ganz & (np.maximum(ka[:, :-1], ka[:, 1:]) < .2)
    ix = np.arange(N * Z).reshape(N, Z)
    i, j = np.nonzero(zelle)
    f = np.concatenate([np.stack([ix[i, j], ix[i, j + 1], ix[i + 1, j + 1]], 1), np.stack([ix[i, j], ix[i + 1, j + 1], ix[i + 1, j]], 1)])
    fuss = np.clip(1 - (P[..., 2] + .02) / .35, 0, 1)
    fern = np.clip(L / .10, 0, 1)
    # weiß wird Wasser erst durch Luft: beim Aufschlag und nach etwas freiem Fall
    fall = np.zeros_like(L)
    for k in range(1, Z):
        fall[:, k] = np.where(L[:, k] > .03, fall[:, k - 1] + .02, fall[:, k - 1] * .94)
    # Schon an der Kante ist etwas Luft darin, danach wird es allmählich weißer; jede Strähne beginnt woanders
    wo = nd.gaussian_filter1d(np.random.default_rng(5).normal(size=(N, 1)), 3, axis=0, mode="nearest")
    wo = .16 * wo / (wo.std() + 1e-9)
    ab = np.clip(fall / .06, 0, 1)
    weiss = np.maximum(W, ab * np.clip(.38 + (fall + wo - .05) / 1.5, .30, .85))
    weiss = np.clip(nd.gaussian_filter(weiss, (2.5, 9), mode="nearest"), 0, 1)
    daten = np.stack([np.clip(rand / .16, 0, 1), weiss, fuss, U + 0 * t, np.broadcast_to(t, U.shape[:1] + t.shape[1:]), fern], 2).reshape(-1, 6)
    v = P.reshape(-1, 3)
    # Umlauf nach vorn oben
    fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    kehrt = (fn * licht.reshape(-1, 3)[f[:, 0]]).sum(1) < 0
    f[kehrt] = f[kehrt][:, ::-1]
    b, inv = np.unique(f, return_inverse=True)
    return v[b], inv.reshape(-1, 3), daten[b], licht.reshape(-1, 3)[b]


wv, wf, wd, wn, m = [], [], [], [], 0
for k, (start, breite, n, dick, haft) in enumerate(WASSER):
    bahnen = rinne(start, breite, n, haft, seed=k)
    v, f, d, nn = haut(*bahnen, dick, 3.0 * k)
    wv.append(v); wf.append(f + m); wd.append(d); wn.append(nn); m += len(v)
    if k == 0:                                                                            # zweite Lage davor mit eigenen Strähnen: von der Seite hat das Wasser Tiefe
        luft_ = np.clip(d[:, 1], 0, 1)[:, None]
        v2 = v + nn * (.030 + .045 * luft_ * d[:, :1]) + np.array([.02, 0, 0])
        d2 = d.copy()
        d2[:, 0] *= .8; d2[:, 1] *= .85; d2[:, 3] += 9.37
        wv.append(v2); wf.append(f + m); wd.append(d2); wn.append(nn); m += len(v)
wv, wf, wd, wn = (np.concatenate(x) for x in (wv, wf, wd, wn))
print("Wasserhaut", len(wf), "Dreiecke, von", wv.min(0).round(2), "bis", wv.max(0).round(2), "Fuß", wv[wv[:, 2] < .05].mean(0).round(2))
# Gischt: drei gewölbte, durchsichtige Schleier vor dem Fuß. Tropfen und Dunst rechnet FALL_HLSL, erkennbar an der Laufzeit (v im Spiel 3 bis 4,2).
unten = np.abs(wv[:, 2]) < .04                                                            # wo wie viel weißes Wasser ankommt
ort = np.linspace(-.85, 1.75, 40)
viel = nd.gaussian_filter1d(np.histogram(wv[unten, 0], np.linspace(-.85 - 1 / 30, 1.75 + 1 / 30, 41), weights=wd[unten, 1])[0].clip(0, 14), 1.6, mode="constant")
viel /= viel.max()
print("Aufprall:", " ".join("%.2f:%.2f" % x for x in zip(ort[::2], viel[::2])))
for k, vor in enumerate((.05, .17, .30)):
    gx, gz = np.meshgrid(np.linspace(-.85, 1.75, 40), np.linspace(-.02, 1.0, 9), indexing="ij")
    gy = np.full(gx.shape, 9.)
    for i in range(40):                                                                    # vor dem Wasser, dem Fuß entlang
        nah_ = wv[(np.abs(wv[:, 0] - gx[i, 0]) < .25) & (wv[:, 2] < .25)]
        gy[i] = np.percentile(nah_[:, 1], 10) if len(nah_) else np.nan
    m = np.isfinite(gy[:, 0])
    gy[:] = nd.gaussian_filter1d(np.interp(gx[:, 0], gx[m, 0], gy[m, 0]), 3, mode="nearest")[:, None] - vor + .10 * gz
    ix = np.arange(gx.size).reshape(gx.shape) + len(wv)
    a_, b_, c_, d_ = ix[:-1, :-1].ravel(), ix[1:, :-1].ravel(), ix[1:, 1:].ravel(), ix[:-1, 1:].ravel()
    wf = np.concatenate([wf, np.stack([a_, b_, c_], 1), np.stack([a_, c_, d_], 1)])
    wv = np.concatenate([wv, np.stack([gx, gy, gz], 2).reshape(-1, 3)])
    wd = np.concatenate([wd, np.stack([0 * gx + k / 2, np.repeat(viel[:, None], 9, 1), 0 * gx, gx, -(gz + 2.1) / 12, 0 * gx], 2).reshape(-1, 6)])
    wn = np.concatenate([wn, np.tile([0, -.5, .866], (gx.size, 1))])
np.savez(os.path.join(OUT, "stufe.npz"), fv=fv, ff=ff, fuv=fuv, spalt=spalt, wv=wv, wf=wf, wd=wd, wn=wn, lauf=np.array(json.load(open(os.path.join(HERE, "bachlauf.json")))))

if len(sys.argv) < 2:
    sys.exit()


def netz(name, v, f, farbe=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(v.tolist(), [], f.tolist())
    me.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    if farbe is not None:
        a = me.color_attributes.new("F", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.c_[farbe[:, :3], np.ones(len(farbe))].astype(np.float32).ravel())
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    return o


def mat(name, farbe, rau, durch=0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value = (*farbe, 1), rau
    b.inputs["Transmission Weight"].default_value, b.inputs["IOR"].default_value = durch, 1.33 if durch else 1.45
    return m


fm = mat("f", (.30, .27, .22), .7)
fo = netz("fels", fv, ff)
fo.data.materials.append(fm)
fo.data.uv_layers.new(name="u").data.foreach_set("uv", fuv[ff.ravel()].astype(np.float32).ravel())
fb = fm.node_tree.nodes.new("ShaderNodeTexImage")
fb.image = bpy.data.images.load(os.path.join(HERE, "quellen", "rock_face_01", "textures", "rock_face_01_diff_2k.jpg"))
fm.node_tree.links.new(fb.outputs[0], fm.node_tree.nodes["Principled BSDF"].inputs[0])
w = mat("w", (.93, .97, .96), .06, 1)
t = w.node_tree
at, mx, we = t.nodes.new("ShaderNodeAttribute"), t.nodes.new("ShaderNodeMixShader"), t.nodes.new("ShaderNodeBsdfDiffuse")
at.attribute_name = "F"
se = t.nodes.new("ShaderNodeSeparateColor")
t.links.new(at.outputs[0], se.inputs[0]); t.links.new(se.outputs[1], mx.inputs[0])
t.links.new(t.nodes["Principled BSDF"].outputs[0], mx.inputs[1]); t.links.new(we.outputs[0], mx.inputs[2])
t.links.new(mx.outputs[0], t.nodes["Material Output"].inputs[0])
netz("wasser", wv, wf, wd).data.materials.append(w)
g_ = np.array([[-6, -8, 0], [2.5, -8, 0], [2.5, 1.6, 0], [-6, 1.6, 0]], float) - [0, 0, .02]
netz("boden", g_, np.array([[0, 1, 2], [0, 2, 3]])).data.materials.append(mat("b", (.07, .06, .045), .15))
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
l = bpy.data.lights.new("s", "AREA"); l.energy, l.size = 900, 3
lo = bpy.data.objects.new("s", l); sc.collection.objects.link(lo); lo.location = (-6, -7, 11)
if "hinten" in sys.argv:
    lo.location = (6, 9, 9)
lo.rotation_euler = (-Vector(lo.location)).to_track_quat("-Z", "Y").to_euler()
wo = bpy.data.worlds.new("w"); sc.world = wo; wo.use_nodes = True
wo.node_tree.nodes["Background"].inputs[0].default_value = (.42, .40, .38, 1)
sc.render.engine = "CYCLES"; sc.cycles.samples = 20; sc.cycles.use_denoising = False
sc.render.resolution_x, sc.render.resolution_y = 1000, 720
sc.view_settings.view_transform = "AgX"
for wo_ in sys.argv[2:] or ["vorn"]:
    von, nach, lens = {"vorn": ((-.6, -13, 4.2), (-.3, 0, 1.5), 62), "nah": ((-1.2, -6, 3.6), (0, 0, 1.4), 50), "oben": ((-3.5, -7, 8.5), (-.2, 0, 1.3), 55), "hinten": ((-3, 12, 4), (-.4, 1, 1.2), 62), "rechts": ((9, -7, 4.5), (.5, .3, 1.2), 62)}[wo_]
    co.location, cam.lens = von, lens
    co.rotation_euler = (Vector(nach) - Vector(von)).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.splitext(sys.argv[1])[0] + "_" + wo_ + ".png"
    bpy.ops.render.render(write_still=True)
