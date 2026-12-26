# -*- coding: utf-8 -*-
"""Macht aus den Foto-Scans die Deko-Teile fürs Terrarium (Blender als Python-Modul: pip install bpy numpy pillow).

  python3 quellen_laden.py && python3 backen.py

Ergebnis:
  Unreal/AntsEverywhere/Rohdaten/Deko/*.glb        Formen (Meter; 1 Einheit in Unreal = 1 cm), ein Material-Platz
  Unreal/AntsEverywhere/Rohdaten/Deko/*.jpg        je Scan: _farbe, _normal (OpenGL), _maske (R = AO, G = Rauheit, B = Deckung)
  Unreal/AntsEverywhere/Rohdaten/Deko/deko.json    Maße zum Prüfen des Imports, Textursatz je Form
  SimCore/include/antsim/DecoShapes.inc            feste Zellen der Steine und Rinden (1-mm-Raster), für die Ameisen

Achsen einer Form (wie im Terrarium): x = rechts (Sim x), y = nach hinten (Sim z), z = oben, cm; z = 0 liegt auf dem Boden.
"""
import json
import math
import os
import random
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
SRC = os.path.join(HERE, "quellen")
OUT = os.path.join(REPO, "Unreal", "AntsEverywhere", "Rohdaten", "Deko")
INC = os.path.join(REPO, "SimCore", "include", "antsim", "DecoShapes.inc")
os.makedirs(OUT, exist_ok=True)
os.makedirs(os.path.join(HERE, "out"), exist_ok=True)

manifest = {}
solids = []
felder = []


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def weld(me):
    """glTF trennt die Punkte an UV-Nähten; wieder verbinden, sonst reißen Glätten und Vereinfachen dort Löcher."""
    bm = bmesh.new()
    bm.from_mesh(me)
    c = [v.co for v in bm.verts]
    size = max(max(p[k] for p in c) - min(p[k] for p in c) for k in range(3))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=size * 1e-5)
    bm.to_mesh(me)
    bm.free()


def load(asset):
    """Alle Mesh-Teile eines Scans, Lage eingerechnet, Meter."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, asset, asset + ".gltf"))
    parts = {}
    for o in [o for o in bpy.data.objects if o not in before]:
        if o.type != "MESH":
            continue
        me = o.data.copy()
        me.transform(o.matrix_world)
        me.materials.clear()
        weld(me)
        parts[o.name] = me
    for o in [o for o in bpy.data.objects if o not in before]:
        bpy.data.objects.remove(o)
    return parts


def coords(me):
    a = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", a)
    return a.reshape(-1, 3)


def bounds(me):
    c = coords(me)
    return c.min(0), c.max(0)


def modify(me, *mods):
    """Blender-Modifier anwenden: ("DECIMATE", {...}), ("SMOOTH", {...})"""
    o = bpy.data.objects.new("tmp", me)
    bpy.context.scene.collection.objects.link(o)
    for typ, props in mods:
        m = o.modifiers.new(typ, typ)
        for k, v in props.items():
            setattr(m, k, v)
    dg = bpy.context.evaluated_depsgraph_get()
    res = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
    bpy.data.objects.remove(o)
    return res


def fit(me, size, rot=(0, 0, 0), sink=0.0, axis=None, foot=False):
    """Drehen, größte Ausdehnung (oder Achse) auf size cm bringen, mittig stellen, um sink (Anteil der Höhe) versenken."""
    me.transform(Matrix.Rotation(rot[2], 4, "Z") @ Matrix.Rotation(rot[1], 4, "Y") @ Matrix.Rotation(rot[0], 4, "X"))
    lo, hi = bounds(me)
    ext = hi - lo
    s = size / float(ext.max() if axis is None else ext[axis])
    c = (lo + hi) / 2
    if foot:                    # Pflanzen stehen auf dem Stängelfuß, nicht auf der Mitte der Blätter
        v = coords(me)
        c = v[v[:, 2] < lo[2] + 0.03 * ext[2]].mean(0)
    me.transform(Matrix.Scale(s, 4) @ Matrix.Translation((-c[0], -c[1], -lo[2] - sink * ext[2])))
    return me


def smooth_shade(me):
    me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))


def tris(me):
    return sum(len(p.vertices) - 2 for p in me.polygons)


def decimate(me, target):
    t = tris(me)
    if t <= target:
        return me
    return modify(me, ("DECIMATE", {"ratio": target / t}))


def save(name, me, tex, krumen=slice(0, 0)):
    """GLB schreiben. Unreal liest glTF (x, y, z) als (x, z, y) · 100; die Form wird so gedreht, dass in Unreal
    X = hinten, Y = rechts, Z = oben herauskommt (Achsen des Terrariums). krumen: Punkte, die ganz Erde sind."""
    smooth_shade(me)
    if tex in ("steine", "felsen", "bachfels", "krume") and not me.color_attributes:     # Eckenfarbe: am Fuß großer Steine klebt Erde, unregelmäßig hoch
        c = coords(me)
        g = np.ones(len(c), np.float32)
        if name.startswith(("SM_Stein_", "SM_Kiesel_")):
            h = min(0.48, 0.62 * float(c[:, 2].max()))
            ns = np.array([noise.noise(Vector(p) * 1.6) + 0.5 * noise.noise(Vector(p) * 6.0) for p in c])
            t = np.clip((c[:, 2] / h + 0.75 * ns - 0.05) / 0.9, 0, 1)
            g = (t * t * (3 - 2 * t)).astype(np.float32)
        nass = np.ones(len(c), np.float32)       # G: 1 = trocken, 0 = nass
        if name.startswith(("SM_Schale_", "SM_Teller")):
            # Außen herum klebt angespülte Erde und zieht in Zungen auf den Stein; Mulde und Lauffläche bleiben sauberer.
            # Der Rand ist unregelmäßig, darum je Richtung am äußersten Punkt der Form messen.
            r, w = np.hypot(c[:, 0], c[:, 1]), np.arctan2(c[:, 1], c[:, 0])
            fach = ((w + math.pi) / (2 * math.pi) * 48).astype(int) % 48
            oben = (c[:, 2] > -0.02) & (np.arange(len(c)) < (krumen.start or len(c)))
            rand = np.array([r[(fach == k) & oben].max() for k in range(48)])
            rel = r / np.interp((w + math.pi) / (2 * math.pi) * 48, np.arange(-1, 50) + 0.5, rand[np.arange(-1, 50) % 48])
            ns = np.array([noise.noise(Vector(p) * 2.2) + 0.5 * noise.noise(Vector(p) * 7.0) + 0.3 * noise.noise(Vector(p) * 19.0) for p in c])
            t = np.clip((0.97 - rel + 0.30 * ns) / 0.22, 0, 1)
            g = (t * t * (3 - 2 * t)).astype(np.float32)
            fleck = np.clip(0.5 + 1.6 * np.array([noise.noise(Vector(p) * 1.3 + Vector((9, 0, 0))) + 0.4 * noise.noise(Vector(p) * 5.0) for p in c]), 0, 1)
            g = np.minimum(g, 1.0 - 0.38 * fleck * np.clip((rel - 0.35) / 0.4, 0, 1)).astype(np.float32)
            inner = {"SM_Schale_Zucker": 0.30, "SM_Schale_Wasser": 0.70}.get(name)
            if inner:            # Benetzter Rand: dunkel und glänzend, zieht unregelmäßig hoch
                t = np.clip((r - inner - 0.035 - 0.05 * ns) / 0.05, 0, 1)
                nass = (t * t * (3 - 2 * t)).astype(np.float32)
                g = np.where(r < inner, 1.0, g).astype(np.float32)
            g[krumen] = 0.0
        a = me.color_attributes.new("Sauber", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.c_[g, nass, g, np.ones(len(g))].astype(np.float32).ravel())
        me.color_attributes.active_color = a
    if tex == "korn" and not me.color_attributes:   # M_Deko_korn liest dort das Licht zwischen den Krümeln (teppich)
        a = me.color_attributes.new("Licht", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.ones(len(me.vertices) * 4, np.float32))
        me.color_attributes.active_color = a
    ex = me.copy()
    ex.transform(Matrix.Scale(0.01, 4) @ Matrix(((0, 1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))))
    if not ex.uv_layers:
        ex.uv_layers.new(name="UVMap")
    if tex == "moos":        # Eckenfarbe: unten im Büschel dunkel (dort kommt kein Licht hin), Spitzen hell
        col = ex.color_attributes.new("Hoehe", "FLOAT_COLOR", "POINT")
        z = coords(ex)[:, 2] * 100.0      # wieder in cm
        g = np.clip(0.35 + 0.65 * (z + 0.05) / 0.45, 0.35, 1.0)
        col.data.foreach_set("color", np.c_[g, g, g, np.ones(len(g))].astype(np.float32).ravel())
        ex.color_attributes.active_color = col
    ex.materials.clear()
    ex.materials.append(bpy.data.materials.get("Deko") or bpy.data.materials.new("Deko"))
    o = bpy.data.objects.new(name, ex)
    ex.name = name
    bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format="GLB", use_selection=True,
                              export_materials="PLACEHOLDER", export_vertex_color="ACTIVE", export_tangents=False, export_animations=False)
    bpy.data.objects.remove(o)
    me.name = "V_" + name      # Original-Achsen für die Vorschau (bild.py)
    me.use_fake_user = True
    lo, hi = bounds(me)
    manifest[name] = {"textur": tex, "dreiecke": tris(me),
                      "min": [round(float(lo[1]), 3), round(float(lo[0]), 3), round(float(lo[2]), 3)],   # Unreal-Achsen, cm
                      "max": [round(float(hi[1]), 3), round(float(hi[0]), 3), round(float(hi[2]), 3)]}
    print("%-20s %6d Dreiecke  %s" % (name, tris(me), manifest[name]["max"]))


def add_solid(name, me, below):
    """Form in 1-mm-Säulen: je Säule erste und letzte feste Zelle (relativ zur Bodenhöhe). Unter der Form bis below mm gefüllt."""
    v = [Vector(p) * 10.0 for p in coords(me).tolist()]   # mm = Zellen
    t = BVHTree.FromPolygons(v, [tuple(p.vertices) for p in me.polygons])
    lo, hi = bounds(me)
    cols = []
    for dz in range(math.floor(lo[1] * 10) - 1, math.ceil(hi[1] * 10) + 2):
        for dx in range(math.floor(lo[0] * 10) - 1, math.ceil(hi[0] * 10) + 2):
            tops, bottoms = [], []
            for ox, oz in ((0, 0), (-0.3, -0.3), (0.3, -0.3), (-0.3, 0.3), (0.3, 0.3)):
                h = t.ray_cast(Vector((dx + ox, dz + oz, 1000.0)), Vector((0, 0, -1)))
                if h[0] is None:
                    continue
                tops.append(h[0].z)
                b = t.ray_cast(Vector((dx + ox, dz + oz, -1000.0)), Vector((0, 0, 1)))
                bottoms.append(b[0].z)
            if len(tops) < 3:
                continue
            top = int(math.floor(sum(tops) / len(tops) + 0.5))          # erste freie Zelle
            bot = max(-below, int(math.floor(sum(bottoms) / len(bottoms) + 0.5)))
            if bot > -1:                                                  # Überhang knapp über dem Boden: auffüllen
                bot = min(bot, 0)
            if top > bot and top > 0:
                cols.append((dx, dz, bot, top))
    solids.append((name, cols))
    # Abstandsfeld der sichtbaren Form (1-mm-Punkte, Einheit 1/40 mm, außen positiv): daran stellen sich die Körper der Ameisen.
    # Unter einer Form ist außen, wenn sie dort eine Unterseite hat (sonst zöge das Feld Ameisen von unten durch den Zweig).
    a0 = [math.floor(lo[0] * 10) - 3, math.floor(lo[1] * 10) - 3, -3]
    n = [math.ceil(hi[k] * 10) + 3 - a0[k] + 1 for k in range(3)]
    data = []
    for y in range(n[2]):
        for z in range(n[1]):
            for x in range(n[0]):
                p = Vector((a0[0] + x, a0[1] + z, a0[2] + y))
                q = t.find_nearest(p)
                h = t.ray_cast(p, Vector((0, 0, 1)))
                inside = h[0] is not None and h[1].z > 0
                data.append(q[3] * (-1 if inside else 1))
    # Zwischen den Punkten wird gemittelt, dünne Zweige kommen dabei zu schmal heraus: um den mittleren Fehler dicker machen
    f = np.array(data).reshape(n[2], n[1], n[0])
    pts = np.array(v) - np.array(a0)
    pts = pts[np.array(v)[:, 2] > 0.3]
    i = np.clip(np.floor(pts).astype(int), 0, np.array(n) - 2)
    w = pts - i
    err = sum(f[i[:, 2] + (k >> 2 & 1), i[:, 1] + (k >> 1 & 1), i[:, 0] + (k & 1)] *
              np.prod([w[:, j] if k >> j & 1 else 1 - w[:, j] for j in range(3)], axis=0) for k in range(8))
    dicker = min(0.35, max(0.0, float(err.mean())))
    print("Feld %-10s Fehler an der Oberfläche %.2f mm, ausgeglichen %.2f mm" % (name, err.mean(), dicker))
    felder.append((name, a0, n, [int(max(-100, min(100, round(40 * (d - dicker))))) for d in data]))


def textures(name, asset, size, normal_size=None, tint=None):
    d = os.path.join(SRC, asset, "textures")

    def rd(suffix, mode):
        for f in os.listdir(d):
            if suffix in f:
                return Image.open(os.path.join(d, f)).convert(mode)
        raise RuntimeError(asset + suffix)
    col = rd("_diff_", "RGB")
    ap = os.path.join(SRC, asset, "alpha.png")
    alpha = Image.open(ap) if os.path.exists(ap) else None
    if alpha is not None:
        a = np.asarray(alpha.convert("I" if alpha.mode.startswith("I") else "L"), np.float32)
        a = a / (65535.0 if a.max() > 255 else 255.0)
        # Farbe über den Blattrand hinaus verlängern, sonst entstehen dunkle Säume
        rgb = np.asarray(col.resize((1024, 1024), Image.LANCZOS), np.float32)
        m = np.asarray(Image.fromarray(a).resize((1024, 1024), Image.BOX))
        solid = m > 0.9
        acc, w = rgb * solid[..., None], solid.astype(np.float32)
        fill, have = acc.copy(), w.copy()
        for _ in range(24):
            f2 = sum(np.roll(fill, s, ax) for s in (1, -1) for ax in (0, 1))
            h2 = sum(np.roll(have, s, ax) for s in (1, -1) for ax in (0, 1))
            new = (have == 0) & (h2 > 0)
            fill[new] = f2[new] / h2[new][..., None]
            have[new] = 1
        fill[have == 0] = acc.sum((0, 1)) / max(1.0, w.sum())
        big = np.asarray(Image.fromarray(fill.clip(0, 255).astype(np.uint8)).resize(col.size, Image.BICUBIC), np.float32)
        aa = np.asarray(Image.fromarray(a).resize(col.size, Image.BILINEAR))[..., None]
        k = np.clip((aa - 0.6) / 0.35, 0, 1)
        col = Image.fromarray((np.asarray(col, np.float32) * k + big * (1 - k)).clip(0, 255).astype(np.uint8))
        alpha = Image.fromarray((a * 255).astype(np.uint8))
    nor = rd("_nor_gl_", "RGB")
    arm = rd("_arm_", "RGB").split()
    al = (alpha if alpha is not None else Image.new("L", col.size, 255)).resize((size, size), Image.LANCZOS)
    mask = Image.merge("RGB", (arm[0].resize((size, size), Image.LANCZOS), arm[1].resize((size, size), Image.LANCZOS), al))
    col.resize((size, size), Image.LANCZOS).save(os.path.join(OUT, name + "_farbe.jpg"), quality=90)
    ns = normal_size or size
    nor.resize((ns, ns), Image.LANCZOS).save(os.path.join(OUT, name + "_normal.jpg"), quality=88, subsampling=0)
    mask.save(os.path.join(OUT, name + "_maske.jpg"), quality=90, subsampling=0)


def join(parts):
    """[(Mesh, Matrix)] zu einem Mesh (UVs bleiben)."""
    bm = bmesh.new()
    for me, mat in parts:
        c = me.copy()
        c.transform(mat)
        bm.from_mesh(c)
        bpy.data.meshes.remove(c)
    me = bpy.data.meshes.new("join")
    bm.to_mesh(me)
    bm.free()
    return me


def pebble(me, size, rot, squash, target, sink, glatt=60):
    """Runder Kiesel aus einem Scan: stark geglättet (die Textur bleibt), leicht flach."""
    me = decimate(me.copy(), 6000)
    me = modify(me, ("SMOOTH", {"factor": 0.5, "iterations": glatt}))
    me = decimate(me, target)
    fit(me, size, rot, 0.0)
    me.transform(Matrix.Diagonal((1, 1, squash, 1)))
    lo, hi = bounds(me)
    me.transform(Matrix.Translation((0, 0, -float(lo[2]) - sink * float(hi[2] - lo[2]))))
    return me


def kachel(name, asset, size, saturation):
    """Kachelbares Foto auf gleichen Mittelwert bringen (0,35 linear): das Material gibt die Farbe je Stein vor."""
    d = os.path.join(SRC, asset, "textures")

    def rd(suffix):
        for f in os.listdir(d):
            if suffix in f:
                return Image.open(os.path.join(d, f)).convert("RGB").resize((size, size), Image.LANCZOS)
        raise RuntimeError(asset + suffix)
    a = (np.asarray(rd("_diff_"), np.float32) / 255.0) ** 2.2
    a = a / a.mean((0, 1))
    lum = a @ np.array([0.3, 0.5, 0.2], np.float32)
    a = lum[..., None] + (a - lum[..., None]) * saturation
    Image.fromarray(((a * 0.35).clip(0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(os.path.join(OUT, name + "_farbe.jpg"), quality=90)
    rd("_nor_gl_").save(os.path.join(OUT, name + "_normal.jpg"), quality=90, subsampling=0)
    arm = rd("_arm_").split()
    Image.merge("RGB", (arm[0], arm[1], Image.new("L", (size, size), 255))).save(os.path.join(OUT, name + "_maske.jpg"), quality=88, subsampling=0)


def naturstein(outline, rows, seed, rough, seg=112):
    """Flacher Naturstein als Ringe: rows = [(Radius(Winkel), Höhe(Winkel))] von unten außen bis zur Mitte oben.
    Danach bekommt die Oberfläche Beulen und Bruchkanten (rough cm), innen (Mulde) weniger."""
    bm = bmesh.new()
    rings = []
    for rad, hgt, _ in rows:
        ring = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            ring.append(bm.verts.new((rad(a) * math.cos(a), rad(a) * math.sin(a), hgt(a))))
        rings.append(ring)
    for k in range(len(rings) - 1):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
    bm.faces.new(rings[-1])
    bm.faces.new(list(reversed(rings[0])))
    me = bpy.data.meshes.new("stein")
    bm.to_mesh(me)
    bm.free()
    me = modify(me, ("SUBSURF", {"levels": 1, "render_levels": 1}))
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.normal_update()
    s = Vector((seed, seed * 1.7, 0))
    mv = []
    for v in bm.verts:
        p = v.co
        r = math.hypot(p.x, p.y)
        w = min(1.0, max(0.12, (r - outline) / 0.12))
        n = noise.fractal(p * 3.2 + s, 1.0, 2.0, 5) + 0.6 * (noise.ridged_multi_fractal(p * 2.1 + s, 1.0, 2.0, 4, 1.0, 2.0) - 1.0)
        mv.append(v.normal * (rough * w * n))
    for v, d in zip(bm.verts, mv):
        v.co += d
    bm.to_mesh(me)
    bm.free()
    return me


def klumpen(seed, sub=2):
    """Erdklümpchen, Durchmesser etwa 0,9: viele Bröckchen zusammengebacken, mit Kerben dazwischen, einigen Bruchflächen und
    rauer Haut. sub = Feinheit der Kugel, aus der es geformt wird; grobe bekommen weniger, größere Bröckchen."""
    r = np.random.default_rng(int(seed * 100))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    e = np.array([v.co.normalized()[:] for v in bm.verts])
    n = {1: 5, 2: 8, 3: 16}.get(sub, 34)
    c = r.normal(size=(n, 3))
    c /= np.linalg.norm(c, axis=1, keepdims=True)
    c *= r.uniform(0.20, 0.36, (n, 1)) * [1.15, 0.95, 0.75]
    R = r.uniform(0.55, 1.0, n) * 0.62 / n ** 0.36
    ce = e @ c.T
    w = R ** 2 - (c ** 2).sum(1) + ce ** 2
    l = np.maximum(np.where(w > 0, ce + np.sqrt(np.maximum(w, 0)), 0).max(1), 0.31)   # nicht tiefer: sonst sieht die Kerbe wie ein Loch aus
    p = r.normal(size=(6, 3))                              # Bruchflächen
    p /= np.linalg.norm(p, axis=1, keepdims=True)
    l = np.minimum(l, (r.uniform(0.30, 0.44, 6) / np.maximum(e @ p.T, 0.05)).min(1))
    for v, q, a in zip(bm.verts, e, l):
        d = Vector(q)
        rau = sum(g * abs(noise.noise(d * f + Vector((seed, f, 0)))) for f, g in ((3.0, 0.10), (7.0, 0.07), (13.0, 0.04))[:max(1, sub - 1)])
        v.co = d * (a + 0.05 - rau)
    me = bpy.data.meshes.new("klumpen")
    bm.to_mesh(me)
    bm.free()
    return me


def krume(seed, sub=6, rau=0.0):
    """Große Erdkrume, Durchmesser etwa 1, die man auf Ameisenhöhe bildfüllend sieht: unregelmäßiger, kantig gebrochener
    Brocken, dicht mit Körnern in drei Größen besetzt. Keine tiefen Kerben: die sahen im Spiel wie Löcher in Knete aus."""
    r = np.random.default_rng(int(seed * 100))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    e = np.array([v.co.normalized()[:] for v in bm.verts])

    def richtungen(n):
        c = r.normal(size=(n, 3))
        return c / np.linalg.norm(c, axis=1, keepdims=True)
    l = np.array([0.47 + 0.16 * noise.noise(Vector(q) * 1.5 + Vector((seed, 0, 0))) + 0.10 * noise.noise(Vector(q) * 3.4 + Vector((0, seed, 0))) for q in e])
    ebenen = richtungen(9)                                 # Bruchflächen, an den Kanten abgerieben
    a = r.uniform(0.36, 0.47, 9) / np.maximum(e @ ebenen.T, 0.05)
    l = (np.c_[a, l] ** -14.0).sum(1) ** (-1 / 14)
    if rau:                                                # kleine Krümel: zerklüftet statt rund wie Kartoffeln
        for f, h in ((2.2, 0.085), (4.6, 0.045))[:max(1, sub - 2)]:
            l += rau * h * (np.array([abs(noise.noise(Vector(q) * f + Vector((seed * 3.1, f, 0)))) for q in e]) * 2.6 - 0.5)
    warp = np.array([noise.noise_vector(Vector(q) * 5.0 + Vector((seed, seed, 0)))[:] for q in e])
    for n, hoch, anteil in ((60, 0.075 - 0.030 * rau, 0.75), (330, 0.040 - 0.018 * rau, 0.8), (1500, 0.018, 0.75))[:max(0, sub - 3)]:      # Körner: jedes verschieden groß
        c, gr = richtungen(n), r.uniform(0.45, 1.0, n) * (r.random(n) < anteil)
        q = e + warp * 0.9 / n ** 0.5
        q /= np.linalg.norm(q, axis=1, keepdims=True)
        w2 = 2.0 * (1.0 - q @ c.T) * n / 9.0               # Abstand zum Korn, 1 = Rand
        h = np.where(gr > 0, gr * np.sqrt(np.maximum(1.0 - w2 / np.maximum(gr, 0.1) ** 2, 0)), 0).max(1)
        l += hoch * (h - 0.45)
    for v, q, d in zip(bm.verts, e, l):
        v.co = Vector(q * d) * 1.0
        v.co.z *= 0.86
    me = bpy.data.meshes.new("krume")
    bm.to_mesh(me)
    bm.free()
    return me


def polster(seed, triebe=46):
    """Moospolster aus echten Blättchen (kein Foto mit Maske), nach Art von Schlafmoos: niedrige, bogige, gefiederte Triebe,
    die kreuz und quer übereinander liegen; winzige Blättchen decken sich wie Schuppen und krümmen sich zur Spitze, der
    Stängel ist kaum zu sehen. UV = (quer 0..1, längs 0..1). Eckenfarbe: R = Licht im Polster (gerechnet), G = Farbton je
    Trieb und Blättchen, B = Anteil braun."""
    r = np.random.default_rng(seed)
    V, F, UV, C = [], [], [], []
    REIHEN = (0.0, 0.30, 0.68, 1.0)
    BREITE = (0.85, 1.0, 0.40, 0.02)

    def vek(*a):
        return np.array(a, np.float64)

    def eins(a):
        return a / max(1e-9, float(np.linalg.norm(a)))

    def blatt(fuss, achse, aussen, laenge, breite, auf, ab, seite, ton, braun):
        """Blättchen: startet im Winkel auf zur Achse, biegt sich bis ab nach außen, Spitze sichelt zur Seite; gewölbt."""
        quer = eins(np.cross(achse, aussen))
        p, n0 = fuss.copy(), len(V)
        for k, t in enumerate(REIHEN):
            if k:
                w = auf + (ab - auf) * 0.5 * (t + REIHEN[k - 1])
                p = p + (math.cos(w) * achse + math.sin(w) * aussen + seite * t) * laenge * (t - REIHEN[k - 1])
            w = auf + (ab - auf) * t
            hoch = math.cos(w) * aussen - math.sin(w) * achse
            b = 0.5 * breite * BREITE[k]
            for q, u in ((-1, 0.0), (0, 0.5), (1, 1.0)):
                V.append(p + quer * b * q + hoch * (0.45 * b if q == 0 else 0.0))
                C.append((1.0, ton, braun))
                UV.append((u, t))
        for k in range(len(REIHEN) - 1):
            for q in (0, 1):
                x = n0 + 3 * k + q
                F.append((x, x + 1, x + 4, x + 3))

    def zweig(start, richtung, laenge, dick, gross, ton, braun0, sinkt):
        """Beblätterter Zweig: biegt sich, hängt zur Spitze hin über (sinkt). Gibt Punkte und Richtungen zurück."""
        n = max(4, int(laenge / 0.035))
        punkte, richt = [start], []
        d, biegen = eins(richtung), r.normal(0, 0.16, 3)
        for k in range(n):
            d = eins(d + biegen * 0.5 + r.normal(0, 0.05, 3) + vek(0, 0, -sinkt / n))
            if punkte[-1][2] < 0.02:
                d = eins(d + vek(0, 0, 0.35))                           # nicht in die Erde wachsen
            richt.append(d)
            punkte.append(punkte[-1] + d * laenge / n)
        n0 = len(V)
        for k in range(n + 1):
            p, t = punkte[k], richt[min(k, n - 1)]
            e1 = eins(np.cross(t, vek(0.3, 0.9, 0.1)))
            e2 = np.cross(t, e1)
            for q in range(5):
                w = q * 2 * math.pi / 5
                V.append(p + (e1 * math.cos(w) + e2 * math.sin(w)) * dick * (1 - 0.7 * k / n if k < n else 0.02))     # Ende spitz, nicht offen
                C.append((1.0, ton, 0.9))
                UV.append((0.5, 0.0))
        for k in range(n):
            for q in range(5):
                F.append((n0 + 5 * k + q, n0 + 5 * k + (q + 1) % 5, n0 + 5 * k + 5 + (q + 1) % 5, n0 + 5 * k + 5 + q))
        zahl, dreh = int(laenge / 0.0046), r.uniform(0, 6.28)
        sichel = eins(r.normal(0, 1, 3) + vek(0, 0, -0.8)) * r.uniform(0.1, 0.45)
        for j in range(zahl):
            t = (j + 0.5) / zahl
            x = t * n
            k = min(n - 1, int(x))
            p, achse = punkte[k] + (punkte[k + 1] - punkte[k]) * (x - k), richt[k]
            w = 2.399963 * j + dreh + r.uniform(-0.3, 0.3)
            e1 = eins(np.cross(achse, vek(0.3, 0.9, 0.1)))
            aussen = e1 * math.cos(w) + np.cross(achse, e1) * math.sin(w)
            l = gross * r.uniform(0.040, 0.064) * (1.0 - 0.55 * t ** 3)
            braun = float(np.clip(braun0 * (1.0 - 1.6 * t) + r.normal(0, 0.10), 0, 1))
            if r.random() < 0.03:
                braun = r.uniform(0.5, 1.0)                             # einzelne welke Blättchen
            blatt(p, achse, aussen, l, l * r.uniform(0.12, 0.18), 0.38 + r.normal(0, 0.12) - 0.2 * t, 0.95 + r.normal(0, 0.28) - 0.6 * t ** 2, sichel,
                  float(np.clip(ton + r.normal(0, 0.10), 0, 1)), braun)
        return punkte, richt

    for i in range(triebe):
        a = 2.399963 * i + r.uniform(-0.6, 0.6)
        d = 0.50 * math.sqrt((i + 0.5) / triebe)
        rand = d / 0.50
        kurs = a + r.normal(0, 1.1)                                     # am Rand eher nach außen, sonst kreuz und quer
        steil = r.uniform(0.35, 1.25) * (1.0 - 0.35 * rand)
        laenge = r.uniform(0.26, 0.50)
        ton, braun0 = r.random(), r.uniform(0.5, 1.3)
        gross = r.uniform(0.8, 1.25)
        ps, ds = zweig(vek(d * math.cos(a), d * math.sin(a), -0.04), vek(math.cos(kurs) * math.cos(steil), math.sin(kurs) * math.cos(steil), math.sin(steil)),
                       laenge, 0.0055, gross, ton, braun0, 0.9)
        seite = eins(np.cross(ds[0], vek(0.05, 0.02, 1.0)))
        aeste = int(r.integers(3, 8))
        for j in range(aeste):                                          # Fiedern abwechselnd links und rechts, zur Spitze kürzer
            t = 0.22 + 0.66 * (j + r.uniform(0, 0.6)) / aeste
            k = min(len(ds) - 1, int(t * len(ds)))
            ri = eins(ds[k] * r.uniform(0.5, 0.9) + seite * (1 if j % 2 else -1) * r.uniform(0.6, 1.0) + vek(0, 0, r.uniform(-0.1, 0.35)))
            zweig(ps[k], ri, laenge * r.uniform(0.22, 0.50) * (1.15 - 0.7 * t), 0.0035, gross * 0.82, float(np.clip(ton + r.normal(0, 0.08), 0, 1)), braun0 * 0.45, 0.5)

    # Licht im Polster: Unreal rechnet den Schatten zwischen den Blättchen nicht, darum steckt er in der Eckenfarbe
    VA = np.array(V)
    baum = BVHTree.FromPolygons([tuple(v) for v in V], F)
    strahlen = []
    for k in range(18):
        z, w = (k + 0.5) / 18, k * 2.39996
        strahlen.append(Vector((math.sqrt(1 - z * z) * math.cos(w), math.sqrt(1 - z * z) * math.sin(w), z)))
    oben = float(np.quantile(VA[:, 2], 0.98))
    for i in range(len(V)):
        p = Vector(V[i])
        frei = sum(1.0 for s in strahlen if baum.ray_cast(p + s * 0.004, s, 0.5)[0] is None) / len(strahlen)
        tief = float(np.clip((V[i][2] + 0.02) / oben, 0, 1))            # daneben steht im Spiel das nächste Polster
        C[i] = (min(1.0, 0.06 + 1.45 * frei * (0.30 + 0.70 * tief)), C[i][1], C[i][2])
    me = bpy.data.meshes.new("polster")
    me.from_pydata([tuple(v) for v in V], [], F)
    uv = me.uv_layers.new(name="UVMap")
    idx = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", idx)
    uv.data.foreach_set("uv", np.array(UV, np.float32)[idx].ravel())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    c = me.color_attributes.new("Moos", "FLOAT_COLOR", "POINT")
    c.data.foreach_set("color", np.c_[np.array(C), np.ones(len(C))].astype(np.float32).ravel())
    me.color_attributes.active_color = c
    me.update()
    return me


def teppich(seed, n=520):
    """Fleck von 7 mm Breite, dicht mit Krümeln (0,15 bis 0,9 mm) und einigen Sandkörnern bedeckt, wie auf den Steam-Bildern:
    lauter lose Bröckchen statt glatter Fläche. Sie stecken gut zur Hälfte in der Erde, darunter ist nichts. UV wie
    koerner(); Eckenfarbe = wie viel Licht zwischen die Krümel fällt (die Kleinteile werfen im Spiel keine Schatten)."""
    r = np.random.default_rng(seed)
    gross = [decimate(krume(seed + 1.7 * k, 5, 0.6), 2600) for k in range(7)]
    mittel = [decimate(krume(seed + 40 + 1.7 * k, 4, 0.8), 800) for k in range(8)]
    klein = [krume(seed + 80 + 1.7 * k, 2, 1.0) for k in range(8)]
    steine = []
    for k in range(5):
        me = krume(seed + 120 + k, 3)                      # abgeriebene Bruchstücke: Bruchflächen ohne Körner darauf
        steine.append(decimate(me, 420))
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    liegt = []
    for i in range(n):
        d = (0.018 + 0.072 * r.random() ** 2.6) if i > 14 else r.uniform(0.055, 0.09)
        for _ in range(30):                                # Platz suchen: Krümel berühren sich, stecken aber nicht ineinander
            w, a = r.uniform(0, 2 * math.pi), math.sqrt(r.random())
            rand = 0.33 + 0.06 * noise.noise(Vector((math.cos(w) * 1.4, math.sin(w) * 1.4, seed)))
            x, y = a * rand * math.cos(w), a * rand * math.sin(w)
            if a > 0.8 and d > 0.05:
                continue                                   # am Rand nur kleine: die Flecken gehen ineinander über
            if all((x - u) ** 2 + (y - v) ** 2 > (0.37 * (d + e)) ** 2 for u, v, e in liegt):
                break
        else:
            continue
        liegt.append((x, y, d))
        sorte = int(r.choice(4, p=(0.025, 0.03, 0.025, 0.92)))
        form = steine if sorte < 3 else gross if d > 0.05 else mittel if d > 0.027 else klein
        me = form[r.integers(len(form))].copy()
        me.transform(Matrix.Translation((x, y, 0.10 * d)) @ Matrix.Rotation(r.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(r.uniform(-0.7, 0.7), 4, "X") @
                     Matrix.Diagonal((d, d * r.uniform(0.75, 1.0), d * r.uniform(0.7, 0.95), 1)))
        vor = len(bm.faces)
        bm.from_mesh(me)
        bpy.data.meshes.remove(me)
        bm.faces.ensure_lookup_table()
        h = float(r.random())
        for f in bm.faces[vor:]:
            for l in f.loops:
                l[uv].uv = (sorte / 5, h)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if max(v.co.z for v in f.verts) < -0.014], context="FACES")
    bm.normal_update()
    baum, richt = BVHTree.FromBMesh(bm), []
    for k in range(28):                                    # Himmel von allen Seiten, Fibonacci-Verteilung
        z, w = (k + 0.5) / 28, k * 2.39996
        richt.append(Vector((math.sqrt(1 - z * z) * math.cos(w), math.sqrt(1 - z * z) * math.sin(w), z)))
    licht = []
    for v in bm.verts:
        p, voll, frei = v.co + v.normal * 0.0008, 1e-6, 0.0
        if p.z < 0:
            licht.append(0.12)
            continue
        for d in richt:
            c = max(0.0, 0.35 + 0.65 * v.normal.dot(d))
            voll += c
            if v.normal.dot(d) > 0 and baum.ray_cast(p, d, 0.12)[0] is None:
                frei += c
        licht.append(0.12 + 0.88 * min(1.0, 1.25 * frei / voll))
    me = bpy.data.meshes.new("teppich")
    bm.to_mesh(me)
    bm.free()
    col = me.color_attributes.new("Licht", "FLOAT_COLOR", "POINT")
    col.data.foreach_set("color", np.repeat(np.c_[licht], 4, 1).astype(np.float32).ravel())
    me.color_attributes.active_color = col
    return me


def mit_erdrand(me, rand, n, seed):
    """Legt n Krümel an den sichtbaren Rand eines Steins, halb darunter geklemmt. Gibt (Form, Punkte der Krümel)."""
    r = np.random.default_rng(int(seed * 100))
    # Keine Dreiecke mit Kanten unter etwa 0,05 mm: die verliert Unreal beim Bauen, dann haben die Krümel Löcher
    fein, grob = ([klumpen(seed + 1.3 * k, sub) for k in range(6)] for sub in (3, 2))
    teile = [(me, Matrix())]
    for i in range(n):
        a = r.uniform(0, 2 * math.pi)
        if noise.noise(Vector((math.cos(a) * 1.6 + seed, math.sin(a) * 1.6, 0))) < r.uniform(-0.55, 0.15):
            continue                                       # Häufchen statt gleichmäßigem Kranz
        g = 0.032 + 0.09 * r.random() ** 3
        q = rand(a) * (0.97 + 0.10 * r.random()) + 0.3 * g
        teile.append(((fein if g > 0.075 else grob)[i % 6], Matrix.Translation((q * math.cos(a), q * math.sin(a), 0.02 + 0.18 * g)) @
                      Matrix.Rotation(r.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(r.uniform(-0.5, 0.5), 4, "X") @ Matrix.Scale(g, 4)))
    vorher = len(me.vertices)
    return join(teile), slice(vorher, None)


def koerner(seed, n, fasern, fein):
    """Fleck von 3 mm Breite mit n Sandkörnern und Krümelchen (0,15 bis 0,5 mm), feinsten Krümeln und ein paar Würzelchen.
    Sorten und Formen nach dem Kinofilm (Tools/IntroLab). UV: u = Sorte (0 Quarz, 1 Ocker, 2 dunkel, 3 Erde, 4 Faser, 5 Nadel) / 5,
    v = Helligkeit; die Farben stehen im Material (M_Deko_korn)."""
    r = np.random.default_rng(seed)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")

    def faerben(faces, sorte):
        h = float(r.random())
        for f in faces:
            for l in f.loops:
                l[uv].uv = (sorte / 5, h)
    for _ in range(n):
        a, d = r.uniform(0, 2 * math.pi), 0.17 * math.sqrt(r.random())
        g = 0.016 + 0.034 * r.random() ** 2.5
        sorte = int(r.choice(4, p=(0.07, 0.13, 0.16, 0.64)))
        lage = Matrix.Translation((d * math.cos(a), d * math.sin(a), 0.14 * g)) @ Matrix.Rotation(r.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(r.uniform(-0.6, 0.6), 4, "X")
        if sorte < 3:            # gebrochenes Mineral: Hülle aus wenigen Punkten
            # stumpfe Bruchflächen mit abgeriebenen Kanten: Kugel, von Ebenen weich beschnitten
            ebenen = r.normal(size=(12, 3))
            ebenen /= np.linalg.norm(ebenen, axis=1, keepdims=True)
            tief, vor = r.uniform(0.27, 0.45, 12), len(bm.faces)
            kugel = bmesh.ops.create_icosphere(bm, subdivisions=3 if g > 0.037 else 2, radius=1.0)["verts"]
            for v in kugel:
                d = np.array(v.co.normalized())
                a = tief / np.maximum(ebenen @ d, 0.05)
                l = min(0.52, float((np.append(a, 0.52) ** -30.0).sum() ** (-1 / 30)))
                l += 0.035 * noise.noise(Vector(d) * 2.3 + Vector((seed, g * 300, 0))) + 0.022 * noise.noise(Vector(d) * 7.0 + Vector((g * 300, seed, 0)))
                v.co = lage @ (Vector(d * l * (1.25, 1.0, 0.82)) * g)
            bm.faces.ensure_lookup_table()
            faerben(bm.faces[vor:], sorte)
        else:
            k = klumpen(seed + r.uniform(0, 50), 3 if g > 0.03 else 2)
            k.transform(lage @ Matrix.Scale(g, 4))
            vor = len(bm.faces)
            bm.from_mesh(k)
            bm.faces.ensure_lookup_table()
            faerben(bm.faces[vor:], sorte)
            bpy.data.meshes.remove(k)
    for _ in range(fein):        # feinste Krümel (0,07 bis 0,13 mm), in Häufchen; noch kleinere zeigt das Bodenmaterial
        if _ % 7 == 0:
            a, d = r.uniform(0, 2 * math.pi), 0.16 * math.sqrt(r.random())
            hx, hy = d * math.cos(a), d * math.sin(a)
        g = 0.0045 + 0.004 * r.random() ** 2
        vor = len(bm.faces)
        for v in bmesh.ops.create_icosphere(bm, subdivisions=1, radius=g * 0.75)["verts"]:
            v.co *= 1 + 0.35 * noise.noise(v.co * 180 + Vector((_ * 3.1, seed, 0)))
        bm.faces.ensure_lookup_table()
        weg = Vector((hx + r.normal(0, 0.022), hy + r.normal(0, 0.022), 0.25 * g))
        for v in {v for f in bm.faces[vor:] for v in f.verts}:
            v.co += weg
        faerben(bm.faces[vor:], int(r.choice(4, p=(0.05, 0.12, 0.13, 0.70))))
    for _ in range(fasern):      # Würzelchen: dreikantige, gebogene Röhrchen
        m = 8
        l, w, kr, dick = 0.10 * 3.0 ** r.random(), r.uniform(0, 6.28), r.normal(0, 0.9), 0.0015 * 1.6 ** r.random()
        p = Vector((r.uniform(-0.08, 0.08), r.uniform(-0.08, 0.08), 0))
        bogen, ringe = 0.02 * r.random(), []
        for j in range(m):
            q = p + Vector((0, 0, 0.004 + bogen * math.sin(j / (m - 1) * math.pi)))
            seite = Vector((-math.sin(w), math.cos(w), 0))
            rad = dick * (1 - 0.5 * j / (m - 1))
            ringe.append([bm.verts.new(q + (seite * math.cos(t) + Vector((0, 0, math.sin(t)))) * rad) for t in (0.5, 2.6, 4.7)])
            p = p + Vector((math.cos(w), math.sin(w), 0)) * (l / m)
            w += kr / m + r.normal(0, 0.15)
        fs = [bm.faces.new((ringe[j][i], ringe[j + 1][i], ringe[j + 1][(i + 1) % 3], ringe[j][(i + 1) % 3])) for j in range(m - 1) for i in range(3)]
        fs += [bm.faces.new(ringe[0]), bm.faces.new(ringe[-1][::-1])]
        faerben(fs, 4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("koerner")
    bm.to_mesh(me)
    bm.free()
    return me


def nadel(seed, l, paar=False):
    """Trockene Kiefernnadel, l cm lang und knapp einen halben Millimeter breit: unten flach mit Rinne, oben gewölbt mit feinen
    Längsriefen, in sich gedreht, vorn stechend spitz. paar: zwei Nadeln aus einer dunklen Scheide, wie sie vom Zweig fallen.
    UV v bleibt unter 0,39: M_Deko_korn zählt den Zufall je Stück dazu, darüber gäbe es einen Farbsprung."""
    r = np.random.default_rng(seed)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    # Querschnitt (quer, hoch) bei halber Breite 1
    schnitt = [(-1.0, 0.10), (-0.86, 0.46), (-0.62, 0.70), (-0.40, 0.90), (-0.20, 0.94), (0.0, 1.05), (0.20, 0.94), (0.40, 0.90), (0.62, 0.70), (0.86, 0.46),
               (1.0, 0.10), (0.55, 0.0), (0.0, 0.16), (-0.55, 0.0)]
    m, n = 34, len(schnitt)

    def rohr(punkte, breite, drehung, ton):
        # Beide Enden laufen rund zu: Ein gerader Schnitt sah aus Ameisenhöhe aus wie ein abgesägtes Rohr
        runde = lambda p, q, b: [(p + (p - q).normalized() * b * 1.5 * math.sin(w), b * math.cos(w)) for w in (0.5, 0.95, 1.3, 1.5)]
        vorn, hinten = runde(punkte[0], punkte[1], breite[0])[::-1], runde(punkte[-1], punkte[-2], breite[-1])
        punkte = [p for p, _ in vorn] + list(punkte) + [p for p, _ in hinten]
        drehung = [drehung[0]] * 4 + list(drehung) + [drehung[-1]] * 4
        breite = [b for _, b in vorn] + list(breite) + [b for _, b in hinten]
        ringe = []
        for j, p in enumerate(punkte):
            d = (punkte[min(j + 1, len(punkte) - 1)] - punkte[max(j - 1, 0)]).normalized()
            e1 = d.cross(Vector((0, 0, 1))).normalized()
            e2 = e1.cross(d)
            w = drehung[j]
            x, y = e1 * math.cos(w) + e2 * math.sin(w), e2 * math.cos(w) - e1 * math.sin(w)
            ringe.append([bm.verts.new(p + (x * q + y * (h - 0.5) * 1.15) * breite[j]) for q, h in schnitt])
        fl = []
        for j in range(len(punkte) - 1):
            for i in range(n):
                f = bm.faces.new((ringe[j][i], ringe[j + 1][i], ringe[j + 1][(i + 1) % n], ringe[j][(i + 1) % n]))
                for lo, jj in zip(f.loops, (j, j + 1, j + 1, j)):
                    lo[uv].uv = (1.0, ton(jj / (len(punkte) - 1)))
                fl.append(f)
        for f in (bm.faces.new(ringe[0]), bm.faces.new(ringe[-1][::-1])):
            for lo in f.loops:
                lo[uv].uv = (1.0, ton(0.0))

    for i in range(2 if paar else 1):
        seite = (1 if i else -1) if paar else 0
        bogen, haken, auf = r.uniform(0.05, 0.14) * (1 if r.random() < 0.5 else -1), r.uniform(-0.05, 0.05), r.uniform(0.0, 0.035)
        oeffnung, lang = seite * r.uniform(0.05, 0.13), l * r.uniform(0.86, 1.0)
        pk, bk, wk = [], [], []
        dreh0, dreh1 = r.uniform(-0.3, 0.3), r.uniform(-0.9, 0.9)
        for j in range(m):
            t = j / (m - 1)
            pk.append(Vector((-0.5 * l + t * lang, seite * 0.010 + oeffnung * l * t ** 0.8 + bogen * l * 4 * t * (1 - t) * 0.6 + haken * l * t ** 3
                              + 0.004 * noise.noise(Vector((t * 4, seed, i))), 0.012 + auf * 4 * t * (1 - t) + 0.006 * noise.noise(Vector((t * 3, i, seed))))))
            bk.append(0.0068 * min(1.0, 0.80 + 1.6 * t) * max(0.10, 1 - t ** 9) * (1 + 0.05 * noise.noise(Vector((t * 11, seed, i)))))
            wk.append(dreh0 + dreh1 * t)
        g = r.uniform(0.10, 0.24)
        rohr(pk, bk, wk, lambda t, g=g: max(0.02, g + 0.12 * math.sin(2.2 * t) - 0.16 * max(0.0, t - 0.88) / 0.12))
    if paar:                                            # Scheide: kurze, dunkle, runzlige Hülse
        z = 9
        pk = [Vector((-0.5 * l - 0.03 + 0.13 * j / (z - 1), 0.0, 0.013)) for j in range(z)]
        rohr(pk, [0.0098 * (0.75 + 0.35 * math.sin(math.pi * min(1.0, 0.2 + j / (z - 1)))) * (1.0 + 0.10 * (j % 2)) for j in range(z)], [0.3] * z, lambda t: 0.0)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("nadel")
    bm.to_mesh(me)
    bm.free()
    return me


def umriss(base, seed, amount):
    """Unrunder, leicht eckiger Umriss wie bei einem Bruchstein."""
    def f(a):
        n = noise.fractal(Vector((math.cos(a) * 0.9 + seed, math.sin(a) * 0.9, seed)), 1.0, 2.0, 3)
        eck = 0.35 * abs(math.sin(1.5 * a + seed)) + 0.25 * abs(math.sin(2.5 * a + 2 * seed))
        return base * (1.0 + amount * (0.55 + 0.9 * n + eck))
    return f


def laeusepflanze(me, height, straight, radius):
    """Gibt (Blätter, Stängel) zurück. Ganze Brennnessel als Blattlauspflanze: unten senkrecht und so dick wie der feste Stängel der Simulation
    (radius cm bis straight cm, dort sitzen die Läuse, darum ohne Blätter), darüber natürlich schlank und gebogen."""
    lo, hi = bounds(me)
    me.transform(Matrix.Scale((height + 1.0) / float(hi[2] - lo[2]), 4) @ Matrix.Translation((0, 0, -float(lo[2]))))
    me.transform(Matrix.Translation((0, 0, -1.0)))
    bm = bmesh.new()
    bm.from_mesh(me)
    seen, isl = set(), []
    for v in bm.verts:
        if v in seen:
            continue
        st, c = [v], []
        seen.add(v)
        while st:
            q = st.pop()
            c.append(q)
            for e in q.link_edges:
                b = e.other_vert(q)
                if b not in seen:
                    seen.add(b)
                    st.append(b)
        isl.append(c)
    isl.sort(key=lambda c: min(v.co.z for v in c) - max(v.co.z for v in c))
    stalk = isl[0]
    P = np.array([v.co[:] for v in stalk])
    zs = np.linspace(P[:, 2].min(), P[:, 2].max(), 60)
    ax, rr = [], []
    last = None
    for z in zs:
        q = P[np.abs(P[:, 2] - z) < 0.16][:, :2]
        if len(q) < 4 and last is not None:
            ax.append(ax[-1])
            rr.append(rr[-1])
            continue
        c = np.median(q, 0)
        d = np.linalg.norm(q - c, axis=1)
        ax.append(c)
        rr.append(float(np.percentile(d, 60)))
        last = c
    ax = np.array(ax)
    for _ in range(6):
        ax[1:-1] = (ax[:-2] + ax[1:-1] * 2 + ax[2:]) / 4
    rr = np.convolve(np.pad(rr, 3, "edge"), np.ones(7) / 7, "valid")
    base = ax[np.argmin(np.abs(zs - straight))].copy()

    def axis(z):
        return Vector((np.interp(z, zs, ax[:, 0]), np.interp(z, zs, ax[:, 1])))

    def bend(z):          # Restkrümmung oberhalb des geraden Teils
        t = min(1.0, max(0.0, (z - straight) / 1.5))
        return (axis(z) - Vector(base)) * t * t * (3 - 2 * t)

    def thick(z):
        t = min(1.0, max(0.0, (z - straight) / (height * 0.9 - straight)))
        return radius * (1 - t) ** 1.3 + max(0.03, float(np.interp(z, zs, rr))) * (1 - (1 - t) ** 1.3)
    knoten = []
    kill = list(stalk)
    for c in isl[1:]:
        q = min(c, key=lambda v: (Vector((v.co.x, v.co.y)) - axis(v.co.z)).length)
        z = q.co.z
        if z < straight + 0.1:
            kill += c
            continue
        d = Vector((q.co.x, q.co.y)) - axis(z)
        out = d.normalized() * (thick(z) * 0.8 - d.length) if d.length > 1e-6 else Vector((0, 0))
        knoten.append(z)
        off = bend(z) - axis(z) + out
        for v in c:
            v.co.x += off.x
            v.co.y += off.y
    bmesh.ops.delete(bm, geom=kill, context="VERTS")
    me2 = bpy.data.meshes.new("laeuse")
    bm.to_mesh(me2)
    bm.free()
    top = float(zs[-1])
    ks = [z for i, z in enumerate(sorted(knoten)) if z > straight and (i == 0 or z - sorted(knoten)[i - 1] > 0.15)]
    return me2, stiel(lambda z: bend(z), thick, top, ks)


def stiel(mitte, dick, top, knoten):
    """Vierkantiger, gerillter Brennnesselstängel mit Brennhaaren. Bild: u rundum, v = Höhe (T_Deko_stiel, siehe stiel_bild)."""
    seg, bm = 40, bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    n = 110
    rings = []

    def punkt(a, z, plus=0.0):
        r = dick(z) * (1.0 + 0.075 * math.cos(4 * a) - 0.05 * max(0.0, math.cos(8 * a + math.pi)))
        r *= 1.0 + 0.22 * sum(math.exp(-((z - k) / 0.05) ** 2) for k in knoten)
        if z < 0.25:
            r *= 1.0 + 0.45 * ((0.25 - max(0.0, z)) / 0.25) ** 2          # Wurzelhals
        r *= 1.0 + 0.03 * noise.noise(Vector((math.cos(a), math.sin(a), z * 2.0)))
        c = mitte(z)
        return Vector((c.x + (r + plus) * math.cos(a), c.y + (r + plus) * math.sin(a), z))
    hs = [-1.0 + (top + 1.0) * i / (n - 1) for i in range(n)]
    for z in hs:
        rings.append([bm.verts.new(punkt(2 * math.pi * i / seg, z)) for i in range(seg)])
    V = lambda z: 0.99 * (z + 1.0) / (top + 1.0)      # die obersten Bildzeilen gehören den Haaren
    for k in range(n - 1):
        for i in range(seg):
            j = (i + 1) % seg
            fc = bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
            for l, (q, w) in zip(fc.loops, ((i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1))):
                l[uv].uv = (q / seg, V(hs[w]))
    fc = bm.faces.new(rings[-1])
    for l in fc.loops:
        l[uv].uv = (0.5, 0.98)
    rnd = random.Random(11)
    for _ in range(420):       # Brennhaare: kurz und fein, sonst wirken sie nah wie Stacheln
        z = rnd.uniform(0.15, top - 0.1)
        a = rnd.randrange(4) * math.pi / 2 + rnd.gauss(0, 0.28)
        p = punkt(a, z, -0.002)
        l = 0.010 + 0.018 * rnd.random() ** 2
        d = Vector((math.cos(a), math.sin(a), rnd.uniform(-0.5, 0.2)))
        s1, s2 = Vector((-math.sin(a), math.cos(a), 0)) * 0.0013, Vector((0, 0, 0.0013))
        vs = [bm.verts.new(p + s1 - s2), bm.verts.new(p - s1 - s2), bm.verts.new(p + s2 * 1.4)]
        t = bm.verts.new(p + d * l)
        for x, y in ((0, 1), (1, 2), (2, 0)):
            fc = bm.faces.new((vs[y], vs[x], t))
            for q in fc.loops:
                q[uv].uv = (rnd.uniform(0.1, 0.9), 0.998)       # heller Streifen ganz oben im Bild
    me = bpy.data.meshes.new("stiel")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    stiel_bild(top, knoten)
    return me


def stiel_bild(top, knoten, w=512, h=4096):
    """Oberfläche des Stängels: Farben vom Scan (olivgrün, an Fuß und Knoten rotbraun), Längsfasern und Rillen gerechnet."""
    g = np.random.default_rng(5)

    def rausch(kx, ky):      # rundum und in der Höhe nahtloses Rauschen, kx/ky Perioden
        fx, fy = np.fft.fftfreq(w) * w, np.fft.fftfreq(h) * h
        amp = np.exp(-(fx[None, :] / kx) ** 2 - (fy[:, None] / ky) ** 2)
        r = np.fft.ifft2(np.fft.fft2(g.standard_normal((h, w))) * amp).real
        return (r / r.std()).astype(np.float32)
    v = np.linspace(1, 0, h, dtype=np.float32)[:, None]        # Bildzeile 0 = oben
    z = v * (top + 1.0) - 1.0
    a = np.linspace(0, 2 * np.pi, w, endpoint=False, dtype=np.float32)[None, :]
    faser, grob, fleck, korn = rausch(70, 26), rausch(16, 9), rausch(4, 14), rausch(150, 1100)
    kante = 0.5 + 0.5 * np.cos(4 * a)
    rot = np.exp(-np.clip(z, 0, None) / 1.3) * 0.75 + sum(np.exp(-((z - k) / 0.11) ** 2) for k in knoten) * 0.6
    rot = np.clip(rot + 0.16 * grob + 0.12 * fleck + 0.30 * kante - 0.12, 0, 1)[..., None]
    gruen = np.array([0.150, 0.190, 0.045], np.float32) * (1 + 0.16 * fleck[..., None])
    hell = np.array([0.300, 0.330, 0.120], np.float32)
    braun = np.array([0.130, 0.055, 0.040], np.float32)
    t = np.clip(0.35 + 0.22 * faser + 0.12 * grob, 0, 1)[..., None]
    c = gruen * (1 - t) + hell * t
    c = c * (1 - 0.8 * rot) + braun * (1 + 0.5 * t) * 0.8 * rot
    warzen = np.clip(rausch(60, 420) - 2.3, 0, 1)[..., None]      # helle Haaransätze
    c = c * (1 - warzen) + np.array([0.42, 0.42, 0.24]) * warzen
    c *= (0.70 * (1 + 0.05 * korn) * (0.72 + 0.28 * kante))[..., None]      # Rillen dunkler
    c[:24] = (0.34, 0.37, 0.18)       # Haare
    hoehe = 0.5 * faser + 0.35 * grob + 0.12 * korn + 1.2 * warzen[..., 0]
    dx = (np.roll(hoehe, -1, 1) - np.roll(hoehe, 1, 1)) * 0.9
    dy = (np.roll(hoehe, 1, 0) - np.roll(hoehe, -1, 0)) * 0.9
    nn = np.stack((-dx, -dy, np.ones_like(dx) * 1.6), -1)
    nn[:24] = (0, 0, 1)
    nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
    au = np.clip(0.92 + 0.05 * faser, 0, 1)
    ro = np.clip(0.52 - 0.05 * faser + 0.1 * rot[..., 0], 0.3, 1)
    out = lambda x, n: Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, "T_Deko_stiel_" + n + ".jpg"), quality=90, subsampling=0)
    out(np.clip(c, 0, 1) ** (1 / 2.2), "farbe")
    out(nn * 0.5 + 0.5, "normal")
    out(np.stack((au, ro, np.ones_like(au)), -1), "maske")


def laub():
    """Falllaub: Blätter vom Brennnessel-Scan, vertrocknet umgefärbt und flach gewellt. Maß 1 = 1 cm."""
    d = os.path.join(SRC, "nettle_plant", "textures")

    def rd(suffix):
        return Image.open(os.path.join(d, next(f for f in os.listdir(d) if suffix in f))).convert("RGB").resize((2048, 2048), Image.LANCZOS)
    a = Image.open(os.path.join(SRC, "nettle_plant", "alpha.png"))
    a = np.asarray(a.convert("I" if a.mode.startswith("I") else "L"), np.float32)
    al = Image.fromarray(a / (65535.0 if a.max() > 255 else 255.0)).resize((2048, 2048), Image.BILINEAR)
    boxes = [(34, 106, 434, 506), (755, 1275, 1205, 1725), (50, 590, 460, 1000), (1640, 1570, 2000, 1930)]
    dif, nor = rd("_diff_"), rd("_nor_gl_")
    A, F, N = np.zeros((1024, 1024), np.float32), np.zeros((1024, 1024, 3), np.float32), np.zeros((1024, 1024, 3), np.float32)
    g = np.random.default_rng(3)
    for k, b in enumerate(boxes):
        y, x = (k // 2) * 512, (k % 2) * 512
        m = np.asarray(al.crop(b).resize((512, 512), Image.BILINEAR)) > 0.5
        s = np.zeros_like(m)               # nur das Blatt in der Mitte, nicht die Nachbarn
        s[200:312, 200:312] = m[200:312, 200:312]
        while True:
            t = s | np.roll(s, 1, 0) | np.roll(s, -1, 0) | np.roll(s, 1, 1) | np.roll(s, -1, 1)
            t &= m
            if (t == s).all():
                break
            s = t
        s[:3] = s[-3:] = False
        # Sägezähne der Brennnessel weg: glatter, leicht welliger Rand wie Buche (0, 1, 3); 2 behält einen groben Rand
        w = np.asarray(Image.fromarray(s.astype(np.float32) * 255).convert("L").filter(ImageFilter.GaussianBlur((15, 17, 6, 13)[k])), np.float32) / 255
        s &= w > 0.55
        rest, s = s, np.zeros_like(s)       # abgetrennte Splitter weg
        s[200:312, 200:312] = rest[200:312, 200:312]
        while True:
            t = (s | np.roll(s, 1, 0) | np.roll(s, -1, 0) | np.roll(s, 1, 1) | np.roll(s, -1, 1)) & rest
            if (t == s).all():
                break
            s = t
        s[:, :3] = s[:, -3:] = False
        c = (np.asarray(dif.crop(b).resize((512, 512), Image.LANCZOS), np.float32) / 255) ** 2.2
        l = c @ np.array([0.3, 0.55, 0.15], np.float32)
        q = np.sort(l[s])
        l = np.clip((l - q[len(q) // 50]) / (q[-len(q) // 50] - q[len(q) // 50]), 0, 1)
        fl = np.asarray(Image.fromarray(g.standard_normal((9, 9)).astype(np.float32)).resize((512, 512), Image.BICUBIC))
        fl2 = np.asarray(Image.fromarray(g.standard_normal((40, 40)).astype(np.float32)).resize((512, 512), Image.BICUBIC))
        t = np.clip(0.15 + 0.75 * l + 0.10 * fl + 0.07 * fl2, 0, 1)[..., None]
        # vier Stufen der Zersetzung: rostbraun, hell strohig, dunkelbraun mit Fraßlöchern, fast Erde
        lo, hi = (((0.070, 0.032, 0.011), (0.25, 0.135, 0.048)), ((0.085, 0.050, 0.021), (0.28, 0.185, 0.080)),
                  ((0.038, 0.022, 0.009), (0.175, 0.105, 0.042)), ((0.026, 0.016, 0.010), (0.105, 0.064, 0.036)))[k]
        yy, xx = np.mgrid[0:512, 0:512]
        krumm = 11 * fl + 9 * fl2       # ausgefranst, nicht gestanzt
        for _ in range((2, 3, 9, 14)[k]):                  # Fraßlöcher und ausgefranster Rand
            i = g.choice(len(np.nonzero(s)[0]))
            cy, cx, rr = np.nonzero(s)[0][i], np.nonzero(s)[1][i], g.uniform(7, (16, 18, 34, 40)[k])
            weg = np.hypot(yy - cy, (xx - cx) * g.uniform(0.7, 1.3)) + krumm < rr
            t = np.where(np.hypot(yy - cy, xx - cx) + krumm < rr + 9, t[..., 0] * 0.55, t[..., 0])[..., None]     # dunkler Saum
            s = s & ~weg
        A[y:y + 512, x:x + 512] = s
        F[y:y + 512, x:x + 512] = np.array(lo) * (1 - t) + np.array(hi) * t
        N[y:y + 512, x:x + 512] = np.asarray(nor.crop(b).resize((512, 512), Image.LANCZOS), np.float32) / 255
        n = 30
        rolle, wurf = (0.75, 0.45, 1.0, 0.6)[k], (0.35, -0.25, 0.5, 0.2)[k]
        bm = bmesh.new()
        uv = bm.loops.layers.uv.new("UVMap")
        grid = [[None] * (n + 1) for _ in range(n + 1)]
        for i in range(n + 1):
            for j in range(n + 1):
                px, py = j / n - 0.5, i / n - 0.5
                z = 0.03 + 0.03 * noise.noise(Vector((px * 3 + 7 * k, py * 3, 1))) + 0.12 * (px * px + py * py) * (0.6 + noise.noise(Vector((px * 2, py * 2 + 5 * k, 3))))
                # trocken gerollt: Ränder hoch, Blatt in der Länge gebogen, mit Knicken
                z += rolle * 0.42 * abs(px * 0.8 + py * 0.25) ** 1.7 * (1 + 0.8 * noise.noise(Vector((py * 2.5, k, 9)))) * 2
                z += wurf * 0.5 * py * py + 0.030 * noise.noise(Vector((px * 9, py * 9 + 3 * k, 5)))
                grid[i][j] = bm.verts.new((px * (1 - 0.16 * rolle), py, z))
        for i in range(n):
            for j in range(n):
                cs = ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j))
                px = [(int(x + 511 * (jj / n)), int(y + 511 * (1 - ii / n))) for ii, jj in cs]
                if not A[min(p[1] for p in px):max(p[1] for p in px) + 1, min(p[0] for p in px):max(p[0] for p in px) + 1].any():
                    continue
                fc = bm.faces.new([grid[ii][jj] for ii, jj in cs])
                for lp, p in zip(fc.loops, px):
                    lp[uv].uv = ((p[0] + 0.5) / 1024, 1 - (p[1] + 0.5) / 1024)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        me = bpy.data.meshes.new("laub")
        bm.to_mesh(me)
        bm.free()
        save("SM_Laub_" + "ABCD"[k], me, "laub")
    fill = F[A > 0].mean(0)
    F = np.where(A[..., None] > 0, F, fill)
    N = np.where(A[..., None] > 0, N, (0.5, 0.5, 1.0))
    out = lambda v, nme: Image.fromarray((np.clip(v, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, "T_Deko_laub_" + nme + ".jpg"), quality=90, subsampling=0)
    out(F ** (1 / 2.2), "farbe")
    out(N, "normal")
    out(np.stack((np.full_like(A, 0.95), np.full_like(A, 0.72), A), -1), "maske")


def main():
    reset()
    rnd = random.Random(7)
    # ---- Steine
    st = load("namaqualand_stones_01")
    ro = load("namaqualand_rocks_01")
    platte = fit(decimate(st["namaqualand_stones_01_d"].copy(), 9000), 4.6, (0, 0, math.radians(18)), 0.42)
    save("SM_Stein_Platte", platte, "steine")
    add_solid("Platte", platte, 5)
    grau = pebble(ro["namaqualand_rocks_02_c"], 2.3, (0, 0, 0.6), 1.15, 6000, 0.36)
    save("SM_Stein_Grau", grau, "felsen")
    add_solid("Grau", grau, 6)
    hell = fit(decimate(st["namaqualand_stones_01_b"].copy(), 7000), 1.9, (0, 0, 2.0), 0.40)
    save("SM_Stein_Braun", hell, "steine")
    add_solid("Braun", hell, 6)
    kiesel = [("A", st["namaqualand_stones_01_e"], "steine", 1.05, 0.75), ("B", ro["namaqualand_rocks_02_d"], "felsen", 0.85, 0.8),
              ("C", st["namaqualand_stones_01_c"], "steine", 0.7, 0.8), ("D", ro["namaqualand_rocks_02_b"], "felsen", 0.95, 0.7)]
    for n, me, tex, size, sq in kiesel:
        k = pebble(me, size, (0.2, 0.1, rnd.uniform(0, 6)), sq, 1500, 0.35)
        save("SM_Kiesel_" + n, k, tex)
        add_solid("Kiesel" + n, k, 3)
    # Kies: kleine Körner (2–3 mm), Größe 1 cm = Maß 1, das Spiel verkleinert sie
    # Am Bach liegen auch bis 1 cm große davon: flach und kantengerundet wie Bachsteine, keine Kugeln
    for n, me, sq, glatt in (("A", st["namaqualand_stones_01_e"], 0.70, 16), ("B", ro["namaqualand_rocks_02_d"], 0.80, 10), ("C", ro["namaqualand_rocks_02_a"], 0.62, 12)):
        save("SM_Kies_" + n, pebble(me, 1.0, (0.3, 0.2, rnd.uniform(0, 6)), sq, 1600, 0.25, glatt), "bachfels")
    kachel("T_Stein_hell", "rock_boulder_dry", 2048, 0.6)
    kachel("T_Stein_grau", "rock_08", 2048, 0.8)
    kachel("T_Erde", "brown_mud_03", 1024, 0.7)

    # ---- Rinde, Zweige
    bark = load("bark_debris_01")
    r1 = fit(decimate(bark["bark_debris_01_d"].copy(), 9000), 4.8, (0, 0, math.radians(68)), 0.38)
    save("SM_Rinde_A", r1, "rinde")
    add_solid("RindeA", r1, 4)
    r2 = fit(decimate(bark["bark_debris_01_b"].copy(), 8000), 3.4, (0, 0, math.radians(-35)), 0.38)
    save("SM_Rinde_B", r2, "rinde")
    add_solid("RindeB", r2, 4)
    for n, k in (("A", "bark_debris_01_a"), ("B", "bark_debris_01_c")):
        save("SM_Rindenkruemel_" + n, fit(decimate(bark[k].copy(), 400), 1.0, (0, 0, rnd.uniform(0, 6)), 0.3), "rinde")
    textures("T_Deko_rinde", "bark_debris_01", 2048)
    br = load("dry_branches_medium_01")
    # fünf feste Stücke in Endgröße, nur wenig im Boden: die Ameisen klettern darüber (Lage in Habitat.cpp)
    for n, k, size, yaw in (("A", "a", 3.2, 0.9), ("B", "b", 2.2, 3.0), ("C", "b", 1.9, 1.6), ("D", "a", 1.8, 4.3), ("E", "b", 2.6, 5.6)):
        me = br["dry_branches_medium_01_" + k].copy()
        lo, hi = bounds(me)
        up = float(hi[2] - lo[2]) > float(max(hi[:2] - lo[:2]))
        me = fit(decimate(me, 3000), size, (math.pi / 2 if up else 0, 0, yaw), 0.25)
        save("SM_Zweig_" + n, me, "zweig")
        add_solid("Zweig" + n, me, 2)
    textures("T_Deko_zweig", "dry_branches_medium_01", 1024)

    # ---- Moos: Büschel aus einzelnen Trieben (Triebe 5–9 mm, Büschel etwa 9 mm breit)
    mo = load("moss_01")
    names = [k for k in mo if "tall" not in k]
    for k in names:                                   # Trieb-Fuß in den Ursprung
        lo, hi = bounds(mo[k])
        c = coords(mo[k])
        foot = c[c[:, 2] < lo[2] + 0.15 * (hi[2] - lo[2])].mean(0)
        mo[k].transform(Matrix.Translation((-float(foot[0]), -float(foot[1]), -float(lo[2]))))
    for n in range(4):
        parts = []
        count = 34
        for i in range(count):
            a = 2.399963 * i + rnd.uniform(-0.4, 0.4)
            r = 0.44 * math.sqrt((i + 0.5) / count)
            k = names[rnd.randrange(len(names))]
            lo, hi = bounds(mo[k])
            h = rnd.uniform(0.50, 0.74) * (1.0 - 0.55 * (r / 0.44) ** 2)      # gewölbtes Polster
            s = h / max(0.016, float(hi[2]))
            tilt = 0.10 + 0.85 * (r / 0.44) + rnd.uniform(-0.15, 0.25)
            m = (Matrix.Translation((r * math.cos(a), r * math.sin(a), -0.07)) @ Matrix.Rotation(a, 4, "Z")
                 @ Matrix.Rotation(tilt, 4, "Y") @ Matrix.Rotation(rnd.uniform(0, 6.28), 4, "Z") @ Matrix.Scale(s, 4))
            parts.append((mo[k], m))
        save("SM_Moos_" + "ABCD"[n], join(parts), "moos")
    textures("T_Deko_moos", "moss_01", 1024)          # SM_Moos nutzt nur noch der Hochzeitsflug (Wiese)
    for n in range(4):                                # im Terrarium: Polster aus echten Blättchen, auch ganz nah scharf
        save("SM_Polster_" + "ABCD"[n], polster(300 + n), "polster")

    # ---- Pflanzen
    ca = load("calathea_orbifolia_01")
    kk = sorted(ca)
    save("SM_Calathea_A", fit(ca[kk[0]].copy(), 5.6, (0, 0, 0.5), 0.0, 2, True), "calathea")
    save("SM_Calathea_B", fit(ca[kk[2]].copy(), 4.2, (0, 0, 2.2), 0.0, 2, True), "calathea")
    textures("T_Deko_calathea", "calathea_orbifolia_01", 2048, 1024)
    fe = load("fern_02")
    kk = sorted(fe)
    save("SM_Farn", fit(fe[kk[1]].copy(), 4.0, (0, 0, 0), 0.0, None, True), "farn")
    textures("T_Deko_farn", "fern_02", 1024)
    so = load("shrub_sorrel_01")
    kk = sorted(so)
    print(kk)
    for n, i, size in (("A", 1, 2.6), ("B", 5, 2.2), ("C", 6, 1.2), ("D", 3, 2.4)):
        save("SM_Klee_" + n, fit(so[kk[i]].copy(), size, (0, 0, 0), 0.0, None, True), "klee")
    textures("T_Deko_klee", "shrub_sorrel_01", 1024)
    an = load("anthurium_botany_01")
    kk = sorted(an)
    save("SM_Blattpflanze", fit(an[kk[3]].copy(), 3.8, (0, 0, 1.0), 0.0, None, True), "blattpflanze")
    textures("T_Deko_blattpflanze", "anthurium_botany_01", 1024)
    # Blattlauspflanze: 1 cm im Boden, Läuse sitzen bis 2,5 cm (Habitat: Radius 1,1 mm)
    ne = load("nettle_plant")
    blatt, stamm = laeusepflanze(ne["nettle_plant_tall_a_LOD0"].copy(), 6.0, 2.6, 0.11)
    save("SM_Laeusepflanze", blatt, "trieb")
    save("SM_Laeusestiel", stamm, "stiel")
    textures("T_Deko_trieb", "nettle_plant", 2048)
    laub()

    # ---- Erdkrümel: unregelmäßige Klümpchen (Maß 1 = 1 cm, Material wie der Boden)
    for n, seed in (("A", 3.0), ("B", 8.4)):
        me = krume(seed)
        me.transform(Matrix.Translation((0, 0, 0.17)))
        save("SM_Krume_" + n, decimate(me, 6000), "krume")

    for n, seed, zahl, fasern in (("A", 5, 14, 0), ("B", 6, 12, 1), ("C", 7, 9, 0), ("D", 8, 7, 1)):
        save("SM_Koerner_" + n, koerner(seed, zahl, fasern, 35), "korn")
    for n, seed in (("A", 21), ("B", 22), ("C", 23)):
        save("SM_Teppich_" + n, teppich(seed), "korn")
    for n, seed, l in (("A", 11, 1.35), ("B", 12, 1.05)):
        save("SM_Nadel_" + n, nadel(seed, l, n == "A"), "korn")

    # ---- Schalen: Natursteine mit ausgehöhlter Mulde. Maße wie Habitat::BuildDish (Rand 1 mm über dem Boden, Innenradius
    # fest); weiter außen fällt der Stein unregelmäßig unter die Erde ab
    for n, inner, depth, seed in (("Zucker", 0.30, 0.20, 1.7), ("Wasser", 0.70, 0.30, 4.1)):
        u = umriss(inner + 0.20, seed, 0.27 if n == "Zucker" else 0.27)
        hole = umriss(inner, seed + 9, 0.035)
        lip = lambda a, q=seed: 0.012 * noise.noise(Vector((math.cos(a) * 1.7 + q, math.sin(a) * 1.7, 3.0)))
        rows = [(lambda a: u(a) * 0.80, lambda a: -depth - 0.16, 0), (lambda a: u(a) * 1.0, lambda a: -depth * 0.75, 0),
                (lambda a: u(a) * 1.03, lambda a: -0.10, 0), (lambda a: u(a) * 0.97, lambda a: -0.01 + lip(a), 0),
                (lambda a: 0.45 * u(a) + 0.55 * (inner + 0.15), lambda a: 0.055 + 2 * lip(a), 0),
                (lambda a: hole(a) + 0.13, lambda a: 0.093 + lip(a), 0), (lambda a: hole(a) + 0.055, lambda a: 0.096 + lip(a), 0),
                (lambda a: hole(a) + 0.012, lambda a: 0.055, 0), (lambda a: hole(a), lambda a: -0.02, 0),
                (lambda a: hole(a) * 0.93, lambda a: -depth * 0.40, 0), (lambda a: hole(a) * 0.80, lambda a: -depth * 0.78, 0),
                (lambda a: hole(a) * 0.55, lambda a: -depth * 0.97, 0), (lambda a: hole(a) * 0.22, lambda a: -depth, 0)]
        me, erde = mit_erdrand(naturstein(inner, rows, seed, 0.014 if n == "Zucker" else 0.028), u, 120 if n == "Zucker" else 190, seed)
        save("SM_Schale_" + n, me, "felsen" if n == "Wasser" else "steine", erde)
        # Wasserspiegel: Höhe 0 = Pegel, am Rand zieht die Oberfläche an der Wand hoch (Meniskus)
        bm = bmesh.new()
        rings = []
        R = inner * 1.07
        for k in range(1, 25):
            q = R * (1 - (1 - k / 24) ** 1.8)
            z = 0.035 * math.exp(-max(0.0, inner * 1.0 - q) / (0.045 if n == "Zucker" else 0.075))
            rings.append([bm.verts.new((q * math.cos(2 * math.pi * i / 72), q * math.sin(2 * math.pi * i / 72), z)) for i in range(72)])
        bm.faces.new(rings[0])
        for k in range(len(rings) - 1):
            for i in range(72):
                j2 = (i + 1) % 72
                bm.faces.new((rings[k][i], rings[k + 1][i], rings[k + 1][j2], rings[k][j2]))
        me = bpy.data.meshes.new("spiegel")
        bm.to_mesh(me)
        bm.free()
        save("SM_Spiegel_" + n, me, "wasser" if n == "Wasser" else "zucker")
    # Futterstein: flache Platte, oben eben (dort laufen die Ameisen), Kante gebrochen
    u = umriss(0.62, 9.3, 0.24)
    lip = lambda a, k: 0.014 * noise.noise(Vector((math.cos(a) * 1.4 + 9 + k, math.sin(a) * 1.4, 1.0)))
    rows = [(lambda a: u(a) * 0.86, lambda a: -0.16, 0), (lambda a: u(a) * 1.02, lambda a: -0.08, 0), (lambda a: u(a) * 1.03, lambda a: 0.0, 0),
            (lambda a: u(a) * 1.0, lambda a: 0.045 + lip(a, 0), 0), (lambda a: u(a) * 0.965, lambda a: 0.088 + lip(a, 0), 0),
            (lambda a: u(a) * 0.90, lambda a: 0.10 + lip(a, 0), 0), (lambda a: u(a) * 0.65, lambda a: 0.10 + 0.6 * lip(a, 2), 0),
            (lambda a: u(a) * 0.35, lambda a: 0.10, 0), (lambda a: u(a) * 0.12, lambda a: 0.10, 0)]
    me, erde = mit_erdrand(naturstein(0.45, rows, 9.3, 0.022), u, 150, 9.3)
    save("SM_Teller", me, "steine", erde)

    # ---- Heizmatte fürs runde Glas: Bogen außen am Zylinder (Innenradius 8,77 cm + Glas), Mitte der Achse = Ursprung
    bm = bmesh.new()
    n, half = 40, math.radians(28)
    cols = []
    for i in range(n + 1):
        a = math.pi - half + 2 * half * i / n
        cols.append([bm.verts.new((q * math.cos(a), q * math.sin(a), z)) for q, z in ((9.11, 1.2), (9.24, 1.2), (9.24, 9.6), (9.11, 9.6))])
    for i in range(n):
        for k in range(4):
            bm.faces.new((cols[i][k], cols[i + 1][k], cols[i + 1][(k + 1) % 4], cols[i][(k + 1) % 4]))
    bm.faces.new(cols[0])
    bm.faces.new(list(reversed(cols[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("matte")
    bm.to_mesh(me)
    bm.free()
    save("SM_Heizmatte_rund", me, "")

    # ---- Marker: Mitte bei (1, 2, 3) cm in Unreal-Achsen; das Spiel erkennt daran eine andere Achslage des Imports
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=0.2)
    me = bpy.data.meshes.new("marker")
    bm.to_mesh(me)
    bm.free()
    me.transform(Matrix.Translation((2, 1, 3)))
    save("SM_Marker", me, "")

    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "out", "teile.blend"))
    alt = os.path.join(OUT, "deko.json")
    if os.path.exists(alt):                  # Formen aus biotop_backen.py stehen in derselben Liste
        with open(alt, encoding="utf-8") as f:
            manifest.update({k: v for k, v in json.load(f).items() if v.get("quelle") == "biotop"})
    with open(alt, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=1, sort_keys=True)
    with open(INC, "w", encoding="utf-8") as f:
        f.write("// Erzeugt von Tools/Deko/backen.py – nicht von Hand ändern.\n"
                "// Steine und Rinden in 1-mm-Säulen: { dx, dz, erste feste Zelle, erste freie Zelle } relativ zu Mitte und Bodenhöhe.\n")
        for n, cols in solids:
            f.write("static const DecoColumn Deco%s[] = {\n" % n)
            for i in range(0, len(cols), 12):
                f.write("    " + " ".join("{%d,%d,%d,%d}," % c for c in cols[i:i + 12]) + "\n")
            f.write("};\n")
        f.write("// Abstand zur sichtbaren Form in 1/40 mm auf 1-mm-Punkten, Reihenfolge x, z, y (Höhe).\n")
        for n, a0, dim, data in felder:
            f.write("static const signed char DecoField%s[] = {\n" % n)
            for i in range(0, len(data), 40):
                f.write(",".join(map(str, data[i:i + 40])) + ",\n")
            f.write("};\n")
            f.write("static const DecoField DecoInfo%s = { DecoField%s, %d, %d, %d, %d, %d, %d };\n" % (n, n, a0[0], a0[2], a0[1], dim[0], dim[2], dim[1]))
    print({n: len(c) for n, c in solids})


def nur(teil):
    """`backen.py polster|nadel|laub`: nur dieses Teil neu, alles andere kommt aus out/teile.blend und deko.json."""
    bpy.ops.wm.open_mainfile(filepath=os.path.join(HERE, "out", "teile.blend"))
    neu = {"SM_Nadel_A": lambda: (nadel(11, 1.35, True), "korn"), "SM_Nadel_B": lambda: (nadel(12, 1.05), "korn")} if teil == "nadel" else {
        "SM_Polster_" + "ABCD"[n]: (lambda n=n: (polster(300 + n), "polster")) for n in range(4)}
    if teil == "laub":
        neu = {}
        laub()
    for name, form in neu.items():
        for me in [m for m in bpy.data.meshes if m.name.startswith("V_" + name)]:
            bpy.data.meshes.remove(me)
        save(name, *form())
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "out", "teile.blend"))
    p = os.path.join(OUT, "deko.json")
    with open(p, encoding="utf-8") as f:
        alt = json.load(f)
    alt.update(manifest)
    with open(p, "w", encoding="utf-8") as f:
        json.dump(alt, f, indent=1, sort_keys=True)


if __name__ == "__main__":
    nur(sys.argv[1]) if sys.argv[1:] else main()
