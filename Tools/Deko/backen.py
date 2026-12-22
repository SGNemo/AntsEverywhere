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
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
SRC = os.path.join(HERE, "quellen")
OUT = os.path.join(REPO, "Unreal", "AntsEverywhere", "Rohdaten", "Deko")
INC = os.path.join(REPO, "SimCore", "include", "antsim", "DecoShapes.inc")
os.makedirs(OUT, exist_ok=True)
os.makedirs(os.path.join(HERE, "out"), exist_ok=True)

manifest = {}
solids = []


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


def save(name, me, tex):
    """GLB schreiben. Unreal liest glTF (x, y, z) als (x, z, y) · 100; die Form wird so gedreht, dass in Unreal
    X = hinten, Y = rechts, Z = oben herauskommt (Achsen des Terrariums)."""
    smooth_shade(me)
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


def pebble(me, size, rot, squash, target, sink):
    """Runder Kiesel aus einem Scan: stark geglättet (die Textur bleibt), leicht flach."""
    me = decimate(me.copy(), 6000)
    me = modify(me, ("SMOOTH", {"factor": 0.5, "iterations": 60}))
    me = decimate(me, target)
    fit(me, size, rot, 0.0)
    me.transform(Matrix.Diagonal((1, 1, squash, 1)))
    lo, hi = bounds(me)
    me.transform(Matrix.Translation((0, 0, -float(lo[2]) - sink * float(hi[2] - lo[2]))))
    return me


def revolve(profile, seg, wobble, seed, uv_scale=0.35):
    """Drehkörper mit unrunder, natürlicher Kante. profile = [(r, z, w)] mit w = wie stark die Stelle wackelt."""
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    rings = []
    for r, z, w in profile:
        ring = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            n = noise.fractal(Vector((math.cos(a) * 1.3 + seed, math.sin(a) * 1.3, z * 1.5)), 1.0, 2.0, 4)
            rr = r * (1 + wobble * w * n)
            zz = z + 0.35 * wobble * w * noise.noise(Vector((math.cos(a) * 2.1 + seed, math.sin(a) * 2.1, r * 3 + 5)))
            ring.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), zz)))
        rings.append(ring)
    for k in range(len(rings) - 1):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
    bm.faces.new(rings[-1])
    bm.faces.new(list(reversed(rings[0])))
    bm.normal_update()
    for f in bm.faces:       # Würfel-Projektion auf die Stein-Textur
        ax = max(range(3), key=lambda q: abs(f.normal[q]))
        for lp in f.loops:
            c = lp.vert.co
            p = [(c.y, c.z), (c.x, c.z), (c.x, c.y)][ax]
            lp[uv].uv = (p[0] * uv_scale + 0.31, p[1] * uv_scale + 0.47)
    me = bpy.data.meshes.new("dreh")
    bm.to_mesh(me)
    bm.free()
    return me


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
    for n, me, tex in (("A", st["namaqualand_stones_01_e"], "steine"), ("B", ro["namaqualand_rocks_02_d"], "felsen"), ("C", ro["namaqualand_rocks_02_a"], "felsen")):
        save("SM_Kies_" + n, pebble(me, 1.0, (0.3, 0.2, rnd.uniform(0, 6)), 0.8, 160, 0.4), tex)
    textures("T_Deko_steine", "namaqualand_stones_01", 2048)
    textures("T_Deko_felsen", "namaqualand_rocks_01", 2048)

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
    for n, k in (("A", "dry_branches_medium_01_a"), ("B", "dry_branches_medium_01_b")):
        me = br[k].copy()
        lo, hi = bounds(me)
        up = float(hi[2] - lo[2]) > float(max(hi[:2] - lo[:2]))
        save("SM_Zweig_" + n, fit(decimate(me, 3000), 1.0, (math.pi / 2 if up else 0, 0, 0.4), 0.25), "zweig")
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
        count = 26
        for i in range(count):
            a = 2.399963 * i + rnd.uniform(-0.4, 0.4)
            r = 0.46 * math.sqrt((i + 0.5) / count)
            k = names[rnd.randrange(len(names))]
            lo, hi = bounds(mo[k])
            h = rnd.uniform(0.42, 0.72) * (1.0 - 0.35 * (r / 0.46) ** 2)
            s = h / max(0.016, float(hi[2]))
            tilt = 0.15 + 0.75 * (r / 0.46) + rnd.uniform(-0.15, 0.25)
            m = (Matrix.Translation((r * math.cos(a), r * math.sin(a), -0.07)) @ Matrix.Rotation(a, 4, "Z")
                 @ Matrix.Rotation(tilt, 4, "Y") @ Matrix.Rotation(rnd.uniform(0, 6.28), 4, "Z") @ Matrix.Scale(s, 4))
            parts.append((mo[k], m))
        save("SM_Moos_" + "ABCD"[n], join(parts), "moos")
    textures("T_Deko_moos", "moss_01", 1024)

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
    # Krone der Blattlauspflanze: Triebspitze mit Blättern (sitzt oben auf dem Stängel)
    ne = load("nettle_plant")
    save("SM_Triebspitze", fit(ne["nettle_plant_small_a_LOD0"].copy(), 2.6, (0, 0, 0), 0.0, 2, True), "trieb")
    textures("T_Deko_trieb", "nettle_plant", 1024)

    # Stängel dazu: 1 cm im Boden bis 4,2 cm darüber, Radius 1,5 mm wie Habitat::Shapes (Läuse sitzen darauf), mit Blattnarben
    prof = []
    for i in range(27):
        z = -1.0 + 5.2 * i / 26
        knot = 0.014 * math.exp(-((z * 0.9) % 1.0 - 0.5) ** 2 / 0.006)
        prof.append((0.150 + knot - 0.018 * max(0.0, z) / 4.2 + 0.03 * math.exp(-max(0.0, z) * 5), z, 0.6))
    save("SM_Staengel", modify(revolve(prof, 18, 0.10, 6.2), ("SUBSURF", {"levels": 1, "render_levels": 1})), "")

    # ---- Erdkrümel: unregelmäßige Klümpchen (Maß 1 = 1 cm, Material wie der Boden)
    for n, seed in (("A", 3.0), ("B", 8.4)):
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.5)
        for v in bm.verts:
            d = v.co.normalized()
            cell = noise.cell_vector(d * 1.9 + Vector((seed, seed, 0)))      # kantige Bruchflächen statt Kugeln
            v.co = d * (0.36 + 0.34 * noise.noise(d * 1.4 + Vector((seed, 0, 0))) + 0.16 * noise.noise(d * 3.3 + Vector((0, seed, 0)))) + cell * 0.09
            v.co.z *= 0.68
        me = bpy.data.meshes.new("krume")
        bm.to_mesh(me)
        bm.free()
        me.transform(Matrix.Translation((0, 0, 0.17)))
        save("SM_Krume_" + n, decimate(me, 120), "krume")

    # ---- Schalen aus Stein: ausgehöhlte Kiesel. Maße wie Habitat::BuildDish (Rand 1 mm über dem Boden, Innenradius frei)
    for n, inner, depth, seed in (("Zucker", 0.30, 0.20, 1.7), ("Wasser", 0.70, 0.30, 4.1)):
        rim = inner + 0.13
        prof = [(rim * 0.75, -depth - 0.12, 1.0), (rim * 1.08, -depth * 0.7, 1.0), (rim * 1.16, -0.04, 1.0), (rim * 1.10, 0.05, 0.8),
                (rim * 1.0, 0.10, 0.4), (inner + 0.05, 0.095, 0.25), (inner + 0.01, 0.05, 0.15), (inner, -0.02, 0.1),
                (inner * 0.93, -depth * 0.55, 0.2), (inner * 0.7, -depth * 0.9, 0.3), (inner * 0.35, -depth, 0.3)]
        me = modify(revolve(prof, 40, 0.10, seed), ("SUBSURF", {"levels": 1, "render_levels": 1}))
        save("SM_Schale_" + n, me, "felsen")
    prof = [(0.40, -0.14, 1), (0.60, -0.10, 1), (0.655, 0.0, 1), (0.635, 0.06, 0.9), (0.59, 0.095, 0.5), (0.45, 0.10, 0.2), (0.2, 0.10, 0.1)]
    save("SM_Teller", modify(revolve(prof, 40, 0.13, 9.3, 0.3), ("SUBSURF", {"levels": 1, "render_levels": 1})), "steine")

    # ---- Marker: Mitte bei (1, 2, 3) cm in Unreal-Achsen; das Spiel erkennt daran eine andere Achslage des Imports
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=0.2)
    me = bpy.data.meshes.new("marker")
    bm.to_mesh(me)
    bm.free()
    me.transform(Matrix.Translation((2, 1, 3)))
    save("SM_Marker", me, "")

    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "out", "teile.blend"))
    with open(os.path.join(OUT, "deko.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=1, sort_keys=True)
    with open(INC, "w", encoding="utf-8") as f:
        f.write("// Erzeugt von Tools/Deko/backen.py – nicht von Hand ändern.\n"
                "// Steine und Rinden in 1-mm-Säulen: { dx, dz, erste feste Zelle, erste freie Zelle } relativ zu Mitte und Bodenhöhe.\n")
        for n, cols in solids:
            f.write("static const DecoColumn Deco%s[] = {\n" % n)
            for i in range(0, len(cols), 12):
                f.write("    " + " ".join("{%d,%d,%d,%d}," % c for c in cols[i:i + 12]) + "\n")
            f.write("};\n")
    print({n: len(c) for n, c in solids})


main()
