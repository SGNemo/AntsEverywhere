# -*- coding: utf-8 -*-
"""Felsstufe und Wasserfall des Bachs: python3 felsfall.py [BILD.png [vorn|nah|oben ...]]
Setzt die Felsen (Scans von Poly Haven, CC0) und rechnet, wie das Wasser wirklich darüber läuft: Eine Reihe Wasserpunkte startet in
der Mulde oben, haftet als Film am Fels, reißt an Kanten ab, fällt, schlägt auf und läuft weiter. Ihre Bahnen ergeben die Wasserhaut.
Ergebnis: out/bach/stufe.npz für bach_backen.py. Achsen: x rechts, y nach hinten, z oben, cm.
Nullpunkt: Spaltenmitte (175, 104), Höhe 0 = Wasserspiegel des Beckens. Platz im Glas: x bis 2,45, y bis 1,55."""
import glob
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from scipy import ndimage as nd

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out", "bach")
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

FELS = {}
for a in ("rock_moss_set_01", "rock_moss_set_02", "namaqualand_rocks_01"):
    da = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=glob.glob(os.path.join(HERE, "quellen", a, "*.gltf"))[0])
    for o in set(bpy.data.objects) - da:
        if o.type == "MESH":
            if len(o.data.polygons) > 12000:                                               # reicht für Steine von 2 cm
                k = o.modifiers.new("d", "DECIMATE")
                k.ratio = 9000 / len(o.data.polygons)
                bpy.context.view_layer.update()
                o.data = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
            c = np.empty(len(o.data.vertices) * 3, np.float32)
            o.data.vertices.foreach_get("co", c)
            c = c.reshape(-1, 3)
            c = (c - (c.max(0) + c.min(0)) / 2) / np.ptp(c, axis=0).max()
            o.data.calc_loop_triangles()
            t = np.empty(len(o.data.loop_triangles) * 3, np.int32)
            o.data.loop_triangles.foreach_get("vertices", t)
            FELS[o.name.split("_")[-1] if "moss" in a else "n" + o.name[-1]] = c, t.reshape(-1, 3)
        bpy.data.objects.remove(o)

exec(open(os.path.join(HERE, "felsfall_plan.py"), encoding="utf-8").read())

fv, ff, basis = [], [], 0
for name, ort, gr, dr in STUFE:
    c, t = FELS[name]
    M = Matrix.Rotation(math.radians(dr[2]), 3, "Z") @ Matrix.Rotation(math.radians(dr[1]), 3, "Y") @ Matrix.Rotation(math.radians(dr[0]), 3, "X")
    c = c * (gr if np.ndim(gr) else (gr,) * 3) @ np.array(M).T + np.array(ort)
    fv.append(c)
    ff.append(t + basis)
    basis += len(c)
fv, ff = np.concatenate(fv), np.concatenate(ff)
print("Fels", len(ff), "Dreiecke, von", fv.min(0).round(2), "bis", fv.max(0).round(2))
BAUM = BVHTree.FromPolygons(fv.tolist(), ff.tolist())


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
                a[i] -= v[i] * 17                                                          # Reibung im Film
        v = v + a * dt * lebt[:, None]
        v += r.normal(0, .5, (n, 3)) * lebt[:, None]
        q = p + v * dt * lebt[:, None]
        wucht *= math.exp(-dt / .045)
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
                        wucht[i] = max(wucht[i], min(1, -vn / 45))
                        v[i] += np.array([(i / max(1, n - 1) - .5) * -vn * 1.1, 0, 0])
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
    n, T = A.shape
    fein = 3                                                                              # quer feiner
    x = np.linspace(0, n - 1, (n - 1) * fein + 1)
    def quer(a):
        a = nd.gaussian_filter1d(nd.gaussian_filter1d(a, .8, axis=0, mode="nearest"), 2.0, axis=1, mode="nearest")
        i = np.minimum(x.astype(int), n - 2); t = (x - i).reshape((-1,) + (1,) * (a.ndim - 1))
        return a[i] * (1 - t) + a[i + 1] * t
    lebt = A[np.round(x).astype(int)]
    P, L, W = quer(P), quer(L), quer(W)
    weg = np.linalg.norm(np.diff(P, axis=1, append=P[:, -1:]), axis=2)
    # Zeilen so wählen, dass die Zellen etwa gleich lang sind (0,02 cm)
    s = np.r_[0, np.cumsum(weg.mean(0))][:-1]
    z = np.interp(np.arange(0, s[-1], .02), s, np.arange(T))
    zi = np.minimum(z.astype(int), T - 2); zt = z - zi
    lang = lambda a: a[:, zi] * (1 - zt.reshape((1, -1) + (1,) * (a.ndim - 2))) + a[:, zi + 1] * zt.reshape((1, -1) + (1,) * (a.ndim - 2))
    P, L, W, lebt = lang(P), lang(L), lang(W), lebt[:, np.round(z).astype(int)]
    N, Z = lebt.shape
    P = nd.gaussian_filter(P, (1.6, 1.6, 0), mode="nearest")                                # keine Falten aus sich kreuzenden Bahnen
    du, dv = np.gradient(P, axis=0), np.gradient(P, axis=1)
    nor = np.cross(du, dv)
    nor /= np.linalg.norm(nor, axis=2, keepdims=True) + 1e-9
    nor *= np.where((nor * np.array([0, -1, .6])).sum(2, keepdims=True) < 0, -1, 1)
    glatt = nd.gaussian_filter(nor, (4, 4, 0), mode="nearest")
    glatt /= np.linalg.norm(glatt, axis=2, keepdims=True) + 1e-9
    falte = (nor * glatt).sum(2) < .35                                                    # hier schlägt die Haut um
    nor = glatt
    breit = np.linalg.norm(du, axis=2)
    rand = np.minimum(np.cumsum(breit, 0), np.cumsum(breit[::-1], 0)[::-1])                  # cm bis zum Rand
    u = np.linspace(0, 1, N)[:, None]
    wulst = np.sqrt(np.clip(1 - (2 * u - 1) ** 2, 0, 1))
    # Strähnen: Die Haut ist quer gewellt, die Wellen wandern leicht
    t = z[None] * dt
    U = u0 + (u - .5) * N * .012
    wel = np.sin(U * 41 + 2.2 * np.sin(t * 31)) * .5 + np.sin(U * 73 + 1.7 * np.sin(t * 47 + 1)) * .3
    P = P + nor * (dick * wulst * (1 + .55 * wel))[..., None]
    zelle = lebt[:-1, :-1] & lebt[1:, :-1] & lebt[1:, 1:] & lebt[:-1, 1:]
    ka = np.linalg.norm(np.diff(P, axis=0), axis=2)
    zelle &= ~(falte[:-1, :-1] | falte[1:, :-1] | falte[1:, 1:] | falte[:-1, 1:])
    zelle &= np.maximum(ka[:, :-1], ka[:, 1:]) < .11                                       # hier ist die Haut zerrissen
    ix = np.arange(N * Z).reshape(N, Z)
    i, j = np.nonzero(zelle)
    f = np.concatenate([np.stack([ix[i, j], ix[i, j + 1], ix[i + 1, j + 1]], 1), np.stack([ix[i, j], ix[i + 1, j + 1], ix[i + 1, j]], 1)])
    fuss = np.clip(1 - (P[..., 2] + .02) / .35, 0, 1)
    fern = np.clip(L / .10, 0, 1)
    # weiß wird Wasser erst durch Luft: beim Aufschlag und nach etwas freiem Fall
    fall = np.zeros_like(L)
    for k in range(1, Z):
        fall[:, k] = np.where(L[:, k] > .03, fall[:, k - 1] + .02, fall[:, k - 1] * .94)
    weiss = np.clip(np.maximum(W * 1.0, np.clip((fall - .25) / 1.1, 0, .75)), 0, 1)
    daten = np.stack([np.clip(rand / .10, 0, 1), weiss, fuss, U + 0 * t, np.broadcast_to(t, U.shape[:1] + t.shape[1:]), fern], 2).reshape(-1, 6)
    v = P.reshape(-1, 3)
    # Umlauf nach vorn oben
    fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    kehrt = (fn * nor.reshape(-1, 3)[f[:, 0]]).sum(1) < 0
    f[kehrt] = f[kehrt][:, ::-1]
    b, inv = np.unique(f, return_inverse=True)
    return v[b], inv.reshape(-1, 3), daten[b], nor.reshape(-1, 3)[b]


wv, wf, wd, wn, m = [], [], [], [], 0
for k, (start, breite, n, dick, haft) in enumerate(WASSER):
    v, f, d, nn = haut(*rinne(start, breite, n, haft, seed=k), dick, 3.0 * k)
    wv.append(v); wf.append(f + m); wd.append(d); wn.append(nn); m += len(v)
wv, wf, wd, wn = (np.concatenate(x) for x in (wv, wf, wd, wn))
print("Wasserhaut", len(wf), "Dreiecke, von", wv.min(0).round(2), "bis", wv.max(0).round(2), "Fuß", wv[wv[:, 2] < .05].mean(0).round(2))
np.savez(os.path.join(OUT, "stufe.npz"), fv=fv, ff=ff, wv=wv, wf=wf, wd=wd, wn=wn, lauf=np.array(json.load(open(os.path.join(HERE, "bachlauf.json")))))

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


netz("fels", fv, ff).data.materials.append(mat("f", (.30, .27, .22), .7))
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
lo.rotation_euler = (-Vector(lo.location)).to_track_quat("-Z", "Y").to_euler()
wo = bpy.data.worlds.new("w"); sc.world = wo; wo.use_nodes = True
wo.node_tree.nodes["Background"].inputs[0].default_value = (.42, .40, .38, 1)
sc.render.engine = "CYCLES"; sc.cycles.samples = 20; sc.cycles.use_denoising = False
sc.render.resolution_x, sc.render.resolution_y = 1000, 720
sc.view_settings.view_transform = "AgX"
for wo_ in sys.argv[2:] or ["vorn"]:
    von, nach, lens = {"vorn": ((-.6, -13, 4.2), (-.3, 0, 1.5), 62), "nah": ((-1.2, -6, 3.6), (0, 0, 1.4), 50), "oben": ((-3.5, -7, 8.5), (-.2, 0, 1.3), 55)}[wo_]
    co.location, cam.lens = von, lens
    co.rotation_euler = (Vector(nach) - Vector(von)).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.splitext(sys.argv[1])[0] + "_" + wo_ + ".png"
    bpy.ops.render.render(write_still=True)
