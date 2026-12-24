# -*- coding: utf-8 -*-
"""Formen und Bilder für das Biotop (Felsen, Bäumchen, Gras, Farne, Kräuter): python3 biotop_backen.py
Eigenes Skript neben backen.py, damit dessen Formen unverändert bleiben. Schreibt GLB, Bilder und Einträge in deko.json.
Maße: 1 = 1 cm in Endgröße, das Spiel streut die Größe noch etwas."""
import json
import math
import os

import bpy
import numpy as np
from mathutils import Matrix, Vector, noise
from PIL import Image

import backen as b
import tiefe as t

fertig = {}


def groesse(me, mass, hoehe=False, tief=0.0, dreh=0.0):
    """Fuß in den Ursprung, größte Breite (oder Höhe) = mass cm, tief = Anteil unter der Erde."""
    c = b.coords(me)
    d = np.ptp(c, axis=0)
    f = c[:, 2] < c[:, 2].min() + 0.06 * d[2]
    s = mass / float(d[2] if hoehe else d[:2].max())
    me = me.copy()
    me.transform(Matrix.Rotation(dreh, 4, "Z") @ Matrix.Scale(s, 4)
                 @ Matrix.Translation((-float(c[f, 0].mean()), -float(c[f, 1].mean()), -float(c[:, 2].min() + tief * d[2]))))
    return me


def schreiben(name, me, textur, textur2=None):
    ex = me.copy()
    ex.transform(Matrix.Scale(0.01, 4) @ Matrix(((0, 1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))))
    ex.color_attributes.active_color = ex.color_attributes[0]
    ex.materials.clear()
    for n in ("Deko", "Deko2")[:2 if textur2 else 1]:
        ex.materials.append(bpy.data.materials.get(n) or bpy.data.materials.new(n))
    if textur2:
        idx = np.empty(len(me.polygons), np.int32)
        me.polygons.foreach_get("material_index", idx)
        ex.polygons.foreach_set("material_index", idx)
    o = bpy.data.objects.new(name, ex)
    ex.name = name
    bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.gltf(filepath=os.path.join(b.OUT, name + ".glb"), export_format="GLB", use_selection=True,
                              export_materials="EXPORT" if textur2 else "PLACEHOLDER", export_vertex_color="ACTIVE", export_tangents=False, export_animations=False)
    bpy.data.objects.remove(o)
    alt = bpy.data.meshes.get("V_" + name)     # Teillauf: sonst hieße die neue Form "V_….001" und bild.py zeigte die alte
    if alt and alt != me:
        bpy.data.meshes.remove(alt)
    me.name, me.use_fake_user = "V_" + name, True
    lo, hi = b.bounds(me)
    rd = lambda v: [round(float(v[1]), 3), round(float(v[0]), 3), round(float(v[2]), 3)]
    fertig[name] = {"quelle": "biotop", "textur": textur, "dreiecke": b.tris(me), "min": rd(lo), "max": rd(hi)}
    if textur2:
        fertig[name]["textur2"] = textur2
    print("%-18s %7d Dreiecke %s %.1f MB" % (name, b.tris(me), fertig[name]["max"], os.path.getsize(os.path.join(b.OUT, name + ".glb")) / 1e6), flush=True)


def bilder(name, asset, teil, mass, maske=None):
    """Farbe, Normalen, Maske (AO, Rauheit, 1) eines Scans ohne Alphamaske."""
    d = os.path.join(b.SRC, asset, "textures")

    def rd(art, mass=mass):
        f = next((f for k in ("_4k", "_2k") for f in sorted(os.listdir(d)) if k in f and teil in f and "_%s_" % art in f), None)
        return Image.open(os.path.join(d, f)).convert("RGB").resize((mass, mass), Image.LANCZOS) if f else None
    rd("diff").save(os.path.join(b.OUT, name + "_farbe.jpg"), quality=90)
    rd("nor_gl").save(os.path.join(b.OUT, name + "_normal.jpg"), quality=88, subsampling=0)
    mass = maske or mass
    arm = rd("arm", mass)
    ao, rau = arm.split()[:2] if arm else (Image.new("L", (mass, mass), 255), rd("rough", mass).split()[0])
    Image.merge("RGB", (ao, rau, Image.new("L", (mass, mass), 255))).save(os.path.join(b.OUT, name + "_maske.jpg"), quality=90, subsampling=0)


def felsen():
    F = {**b.load("rock_moss_set_01"), **b.load("rock_moss_set_02")}
    h = t.hoehenbild(os.path.join(b.SRC, "rock_face_03", "textures", "rock_face_03_disp_2k.jpg"))
    for i, (n, satz, k, mass, dreh, tief, n3, rel) in enumerate((
            ("A", 1, 5, 6.4, 205, 0.20, 160000, 0.030), ("B", 1, 2, 4.2, 60, 0.28, 100000, 0.030), ("C", 2, 9, 2.9, 110, 0.32, 60000, 0.020),
            ("D", 2, 12, 2.3, 20, 0.35, 50000, 0.020), ("E", 2, 7, 3.2, 160, 0.30, 90000, 0.020), ("F", 2, 8, 1.7, 30, 0.35, 40000, 0.018))):
        me = groesse(F["rock_moss_set_%02d_rock%02d" % (satz, k)], mass, tief=tief, dreh=math.radians(dreh))
        q = t.fels(me, h, 3.0, n3, rel, 1.7 + i, 0.8, korn=1.3)
        c = b.coords(q)
        sp = np.empty(len(c), np.float32)
        q.attributes["Spalt"].data.foreach_get("value", sp)
        ns = np.array([noise.noise(Vector(p) * 1.6) + 0.5 * noise.noise(Vector(p) * 6.0) for p in c])
        e = np.clip((c[:, 2] / 0.45 + 0.75 * ns - 0.05) / 0.9, 0, 1)        # am Fuß klebt Erde, wie bei den alten Steinen
        q.attributes.remove(q.attributes["Spalt"])
        a = q.color_attributes.new("Fels", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.c_[sp, e * e * (3 - 2 * e), sp * 0 + 1, sp * 0 + 1].astype(np.float32).ravel())
        schreiben("SM_Fels_" + n, q, "fels%d" % satz)
    for n, k in zip("ABCDE", (8, 9, 12, 10, 11)):        # Splitt: Maß 1, das Spiel verkleinert
        q = groesse(b.decimate(F["rock_moss_set_02_rock%02d" % k].copy(), 1200), 1.0, tief=0.3)
        a = q.color_attributes.new("Fels", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.ones(len(q.vertices) * 4, np.float32))
        for x in list(q.color_attributes):
            if x.name != "Fels":
                q.color_attributes.remove(x)
        schreiben("SM_Splitt_" + n, q, "fels2")
    felsbilder()


def felsbilder():
    """Mehrere Felsen teilen sich ein Foto, darum in 4k."""
    bilder("T_Deko_fels1", "rock_moss_set_01", "", 4096, 2048)
    bilder("T_Deko_fels2", "rock_moss_set_02", "", 4096, 2048)
    b.kachel("T_Stein_fels", "rock_face_03", 2048, 0.6)      # feine Struktur ganz nah, die Maske braucht sie nicht
    os.remove(os.path.join(b.OUT, "T_Stein_fels_maske.jpg"))


def mit_stoffen(asset):
    """Wie b.load, aber die Stoffe (Rinde, Nadeln) bleiben getrennt."""
    vor, aus = set(bpy.data.objects), {}
    bpy.ops.import_scene.gltf(filepath=os.path.join(b.SRC, asset, asset + ".gltf"))
    for o in set(bpy.data.objects) - vor:
        if o.type == "MESH":
            o.data.transform(o.matrix_world)
            holz = [i for i, m in enumerate(o.data.materials) if "bark" in m.name or "branches" in m.name][0]
            idx = np.empty(len(o.data.polygons), np.int32)
            o.data.polygons.foreach_get("material_index", idx)
            o.data.polygons.foreach_set("material_index", (idx != holz).astype(np.int32))      # 0 = Holz, 1 = Nadeln
            aus[o.name] = o.data
        bpy.data.objects.remove(o)
    return aus


def baeume():
    K, T = mit_stoffen("pine_sapling_small"), mit_stoffen("fir_sapling")
    for n, me, hoch, tex, tex2 in (("SM_Kiefer_A", K["pine_sapling_small_b"], 7.0, "borke", "kiefer"), ("SM_Kiefer_B", K["pine_sapling_small_c"], 4.6, "borke", "kiefer"),
                                   ("SM_Tanne_A", T["fir_sapling_c"], 4.3, "tannenholz", "tanne")):
        schreiben(n, t.pflanze(groesse(me, hoch, True, 0.01), steif=0.4, holz=2), tex, tex2)
    bilder("T_Deko_kiefer", "pine_sapling_small", "_twig_", 1024)
    bilder("T_Deko_borke", "pine_sapling_small", "_bark_", 2048, 1024)
    bilder("T_Deko_tanne", "fir_sapling", "_twigs_", 1024)
    bilder("T_Deko_tannenholz", "fir_sapling", "_branches_", 2048, 1024)


def kraeuter():
    for asset, tex, mass, liste in (
            ("grass_medium_02", "halm", 2048, [("SM_Halm_" + n, "grass_medium_02_" + n.lower(), h, True) for n, h in zip("ABCDE", (2.2, 2.0, 2.4, 3.6, 4.4))]),
            ("grass_medium_01", "gras", 2048, [("SM_Gras_" + n, "grass_medium_01_%s_LOD0" % k, h, True) for n, k, h in (
                ("A", "small_a", 1.5), ("B", "small_b", 1.2), ("C", "mid_a", 1.8), ("D", "mid_b", 1.7), ("E", "mid_c", 1.5), ("F", "tiny_a", 1.4), ("G", "tiny_b", 1.1), ("H", "tiny_e", 1.0))])):
        S = b.load(asset)
        al, _ = t.lies_blattbilder(os.path.join(b.SRC, asset))
        for n, k, h, gras in liste:
            schreiben(n, t.pflanze(groesse(S[k], h, True, 0.02), al, 2 if tex == "halm" else 1, gras=gras), tex)
        b.textures("T_Deko_" + tex, asset, mass, 1024)
    for asset, tex, liste in (("fern_02", "wedel", None), ("celandine_01", "kraut", [("SM_Kraut_" + n, "celandine_01_%s_LOD0" % n.lower(), 1.9) for n in "ABCDE"]),
                              ("dandelion_01", "loewenzahn", [("SM_Loewenzahn_A", "dandelion_01_c_LOD0", 1.5), ("SM_Loewenzahn_B", "dandelion_01_d_LOD0", 1.3)])):
        S = b.load(asset)
        if liste is None:
            liste = [("SM_Wedel_" + n, k, g) for n, k, g in zip("ABC", sorted(S), (4.0, 3.8, 4.2))]
        al, no = t.lies_blattbilder(os.path.join(b.SRC, asset))
        for n, k, g in liste:
            schreiben(n, t.echtes_blatt(groesse(S[k], g, False, 0.02), al, no, 1 if asset != "fern_02" else 2, 0.010,
                                        fein=(lambda uv: (uv[:, 0] > 0.45) & (uv[:, 1] > 0.6)) if asset == "dandelion_01" else None), tex)
        b.textures("T_Deko_" + tex, asset, 1024)


def aeste():
    """Zwei dicke trockene Äste mit allen Rillen des Scans, einer für den Vordergrund (Bild und Stoff wie SM_Zweig_*)."""
    S = b.load("dry_branches_medium_01")
    k = sorted(S)
    for n, me, mass, dreh, tief in (("A", S[k[0]], 6.6, 25, 0.12), ("B", S[k[-1]], 4.0, 110, 0.12)):
        q = groesse(me, mass, tief=tief, dreh=math.radians(dreh))
        q.color_attributes.new("Licht", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.ones(len(q.vertices) * 4, np.float32))
        schreiben("SM_Ast_" + n, q, "zweig")


def laeusepflanze():
    """Blätter der Blattlauspflanze mit Dicke und Adern; der Stängel bleibt SM_Laeusestiel, gleiche Maße wie in backen.py."""
    blatt, _ = b.laeusepflanze(b.load("nettle_plant")["nettle_plant_tall_a_LOD0"].copy(), 6.0, 2.6, 0.11)
    al, no = t.lies_blattbilder(os.path.join(b.SRC, "nettle_plant"))
    schreiben("SM_Laeuseblatt", t.echtes_blatt(blatt, al, no, 2, 0.014, starr=True), "triebblatt")


if __name__ == "__main__":
    import sys
    nur = sys.argv[1:]                     # etwa "aeste": nur diese Teile neu, der Rest kommt aus out/biotop.blend
    if nur:
        bpy.ops.wm.open_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
    else:
        b.reset()
    for teil in (laeusepflanze, felsen, felsbilder, baeume, kraeuter, aeste):
        if teil.__name__ in nur or not nur and teil is not felsbilder:
            teil()
    p = os.path.join(b.OUT, "deko.json")
    alles = json.load(open(p, encoding="utf-8"))
    alles.update(fertig)
    json.dump(alles, open(p, "w", encoding="utf-8"), indent=1, sort_keys=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
