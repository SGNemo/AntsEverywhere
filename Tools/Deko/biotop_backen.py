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
from PIL import Image, ImageFilter

import backen as b
import tiefe as t

fertig = {}
SCANS = {3: "boulder_01", 4: "namaqualand_boulder_03", "stamm": "dead_tree_trunk_02"}      # Poly Haven, CC0
STAMM_DREH = 18.0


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


def scan(asset, mass, kipp=(0.0, 0.0), dreh=0.0, tief=0.2, dreiecke=0):
    """Echter Fels oder Stamm aus einem 3D-Scan, unverändert in Form und Foto; nur gekippt, gedreht und verkleinert."""
    me = max(b.load(asset).values(), key=b.tris).copy()
    me.transform(Matrix.Rotation(math.radians(dreh), 4, "Z") @ Matrix.Rotation(math.radians(kipp[0]), 4, "X") @ Matrix.Rotation(math.radians(kipp[1]), 4, "Y"))
    if dreiecke and b.tris(me) > dreiecke:
        me = b.decimate(me, dreiecke)
    me = groesse(me, mass, tief=tief)
    lo, hi = b.bounds(me)                        # Mitte der Fläche in den Ursprung, danach richtet sich die Lage in Habitat.cpp
    me.transform(Matrix.Translation((-0.5 * float(lo[0] + hi[0]), -0.5 * float(lo[1] + hi[1]), 0)))
    return me


def licht_und_erde(me, erde):
    """Eckenfarbe: r = Licht in den Spalten (gerechnet), g = 0 wo am Fuß Erde klebt (erde = Höhe in cm)."""
    c = b.coords(me).astype(np.float64)
    P, _, F = t._lesen(me)                       # trennt Ecken an Nähten: Licht über den nächsten Punkt zurückholen
    from scipy.spatial import cKDTree
    licht = t._himmel(P, t._normalen(P, F), F, 14, 0.5 * float(np.ptp(c, axis=0).max()), 0.002)[cKDTree(P).query(c)[1]]
    ns = np.array([noise.noise(Vector(p) * 1.6) + 0.5 * noise.noise(Vector(p) * 6.0) for p in c])
    e = np.clip((c[:, 2] / erde + 0.75 * ns - 0.05) / 0.9, 0, 1)
    for x in list(me.color_attributes):
        me.color_attributes.remove(x)
    sp = np.clip(0.15 + 0.95 * licht, 0, 1)
    me.color_attributes.new("Fels", "FLOAT_COLOR", "POINT").data.foreach_set(
        "color", np.c_[sp, e * e * (3 - 2 * e), sp * 0 + 1, sp * 0 + 1].astype(np.float32).ravel())
    b.smooth_shade(me)
    return me


def felsen():
    """Felsen G bis L aus zwei echten Scans mit eigenem Foto in 4k. A bis F (weiche Scans mit aufgerechnetem Relief, sahen nach
    Knete aus) bleiben als fertige Dateien nur für Spielstände, in denen sie schon stehen."""
    for n, satz, mass, kipp, dreh, tief in (
            ("G", 3, 6.6, (0, 0), 62, 0.30), ("H", 3, 3.5, (0, 0), 260, 0.34), ("I", 4, 2.9, (0, 0), 20, 0.30),
            ("J", 4, 2.4, (0, 0), 170, 0.42), ("K", 3, 2.2, (0, 90), 40, 0.35), ("L", 4, 1.8, (0, 0), 90, 0.40)):
        schreiben("SM_Fels_" + n, licht_und_erde(scan(SCANS[satz], mass, kipp, dreh, tief), 0.35), "fels%d" % satz)
    for n, kipp in zip("ABCDE", ((0, 0), (90, 0), (0, 90), (180, 30), (50, 60))):        # Splitt: Maß 1, das Spiel verkleinert
        q = scan(SCANS[4], 1.0, kipp, 0, 0.3, 1200)
        for x in list(q.color_attributes):
            q.color_attributes.remove(x)
        q.color_attributes.new("Fels", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.ones(len(q.vertices) * 4, np.float32))
        schreiben("SM_Splitt_" + n, q, "fels4")
    felsbilder()


def stamm():
    """Alter umgestürzter Stamm als Blickfang."""
    schreiben("SM_Stamm", licht_und_erde(scan(SCANS["stamm"], 7.2, (0, 0), STAMM_DREH, 0.22), 0.30), "stamm")
    bilder("T_Deko_stamm", SCANS["stamm"], "", 4096, 2048)


def blattbilder(name, asset, mass, normal=None, adern=0.0):
    """Wie b.textures, aber jenseits des Blattrands läuft die Farbe weich weiter. Die Auffüllung der Scans besteht aus harten
    Streifen quer zum Halm; am geglätteten Rand der Formen sah man sie als Riffel. adern: feine Längsnerven (nur Halme, im Foto senkrecht)."""
    from scipy import ndimage as nd
    d = os.path.join(b.SRC, asset, "textures")

    def rd(art, n):
        return np.asarray(Image.open(os.path.join(d, next(f for f in sorted(os.listdir(d)) if art in f))).convert("RGB").resize((n, n), Image.LANCZOS), np.float32)
    al = Image.open(os.path.join(b.SRC, asset, "alpha.png"))
    al = np.asarray(al.convert("I" if al.mode.startswith("I") else "L"), np.float32)
    al = al / (65535.0 if al.max() > 255 else 255.0)

    def fuellen(bild, n):
        m = np.asarray(Image.fromarray(al).resize((n, n), Image.BOX))
        fest = nd.binary_erosion(m > 0.92, iterations=max(1, n // 1024)).astype(np.float32)
        aus, rest = bild * fest[..., None], 1.0 - fest
        voll = (bild * fest[..., None]).sum((0, 1)) / fest.sum()
        fuell, da = np.zeros_like(bild), np.zeros((n, n), np.float32)
        for s in (n / 700, n / 200, n / 60):         # nah am Rand scharf, weiter weg immer weicher
            g = nd.gaussian_filter(fest, s)
            q = np.stack([nd.gaussian_filter(aus[..., k], s) for k in range(3)], -1) / np.maximum(g, 1e-6)[..., None]
            k = np.clip(g / 0.02, 0, 1) * (1 - da)
            fuell += q * k[..., None]
            da += k
        fuell += voll * (1 - da)[..., None]
        return aus + fuell * rest[..., None]
    nm = normal or mass
    farbe, nor = fuellen(rd("_diff_", mass), mass), fuellen(rd("_nor_gl_", nm), nm)
    if adern:
        r = np.random.default_rng(5)
        for bild, n, k in ((farbe, mass, 0), (nor, nm, 1)):
            z = np.interp(np.arange(n) * 2048 / n, np.arange(2048), nd.gaussian_filter1d(r.standard_normal(2048) if k == 0 else np.random.default_rng(5).standard_normal(2048), 1.6))
            z /= z.std()
            if k == 0:
                bild *= (1 + adern * np.clip(z, -2, 2))[None, :, None]
            else:
                bild[..., 0] -= 127 * 2.2 * adern * np.clip(np.gradient(z) / np.gradient(z).std(), -2, 2)[None, :]
    arm = rd("_arm_", mass)
    if asset == "celandine_01":          # Blattadern: im Foto kaum zu sehen, die Blätter sahen aus wie aus Kunststoff
        l = farbe.mean(-1)
        # Adern nur zart und das fleckige Gewebe ruhiger: Mit starken Adern sah es im Spiel aus wie aufgemalt (PC-Runde 27)
        d = 0.30 * (nd.gaussian_filter(l, mass / 1600) - nd.gaussian_filter(l, mass / 170))
        ruhig = nd.gaussian_filter(l, mass / 90)
        farbe = farbe * ((0.45 * l + 0.55 * ruhig) / np.maximum(l, 4)).clip(0.45, 2.0)[..., None] * (1 + np.clip(d / np.maximum(l, 12), -0.10, 0.14))[..., None]
    speichern = lambda a, art, **kw: Image.fromarray(a.clip(0, 255).astype(np.uint8)).save(os.path.join(b.OUT, "%s_%s.jpg" % (name, art)), **kw)
    speichern(farbe, "farbe", quality=90)
    speichern(nor, "normal", quality=88, subsampling=0)
    speichern(np.stack((arm[..., 0], arm[..., 1], np.asarray(Image.fromarray(al).resize((mass, mass), Image.BOX)) * 255), -1), "maske", quality=90, subsampling=0)


def blaetter():
    """Nur die Bilder der Kräuter und Gräser. Keine gebackenen Nerven: Im Foto liegen viele Halme schräg, dort wurden Querstreifen daraus. ADERN_HLSL rechnet sie."""
    for tex, asset, mass, nm, adern in (("halm", "grass_medium_02", 2048, 1024, 0.0), ("gras", "grass_medium_01", 2048, 1024, 0.0), ("wedel", "fern_02", 1024, None, 0.0),
                                        ("kraut", "celandine_01", 2048, None, 0.0), ("loewenzahn", "dandelion_01", 1024, None, 0.0), ("immergruen", "periwinkle_plant", 2048, 1024, 0.0)):
        blattbilder("T_Deko_" + tex, asset, mass, nm, adern)


def felsbilder():
    for satz in (3, 4):
        bilder("T_Deko_fels%d" % satz, SCANS[satz], "", 4096, 2048)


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


def graeser():
    for asset, tex, mass, liste in (
            ("grass_medium_02", "halm", 2048, [("SM_Halm_" + n, "grass_medium_02_" + n.lower(), h, True) for n, h in zip("ABCDE", (2.2, 2.0, 2.4, 3.6, 4.4))]),
            ("grass_medium_01", "gras", 2048, [("SM_Gras_" + n, "grass_medium_01_%s_LOD0" % k, h, True) for n, k, h in (
                ("A", "small_a", 1.5), ("B", "small_b", 1.2), ("C", "mid_a", 1.8), ("D", "mid_b", 1.7), ("E", "mid_c", 1.5), ("F", "tiny_a", 1.4), ("G", "tiny_b", 1.1), ("H", "tiny_e", 1.0))])):
        S = b.load(asset)
        al, _ = t.lies_blattbilder(os.path.join(b.SRC, asset))
        for n, k, h, gras in liste:
            schreiben(n, t.pflanze(groesse(S[k], h, True, 0.02), al, 2 if tex == "halm" else 1, gras=gras), tex)


def kraeuter():
    for asset, tex, liste in (("fern_02", "wedel", None), ("celandine_01", "kraut", [("SM_Kraut_" + n, "celandine_01_%s_LOD0" % n.lower(), 1.9) for n in "ABCDE"]),
                              ("dandelion_01", "loewenzahn", [("SM_Loewenzahn_A", "dandelion_01_c_LOD0", 1.5), ("SM_Loewenzahn_B", "dandelion_01_d_LOD0", 1.3)])):
        S = b.load(asset)
        if liste is None:
            liste = [("SM_Wedel_" + n, k, g) for n, k, g in zip("ABC", sorted(S), (4.0, 3.8, 4.2))]
        al, no = t.lies_blattbilder(os.path.join(b.SRC, asset))
        # Farn: am Rand der Fiedern zweimal öfter teilen. Zu grob geschnitten wuchsen schmale Fiedern zu einem Band mit Querrillen zusammen
        rand = Image.fromarray((al * 255).astype(np.uint8)).resize((512, 512), Image.BOX)
        rand = (np.asarray(rand.filter(ImageFilter.MaxFilter(5))).astype(int) - np.asarray(rand.filter(ImageFilter.MinFilter(5))) > 100).astype(float)
        for n, k, g in liste:
            schreiben(n, t.echtes_blatt(groesse(S[k], g, False, 0.02), al, no, 2 if asset == "celandine_01" else 1, 0.010 if asset == "dandelion_01" else 0.006, relief=1.0 if asset != "fern_02" else 0.5, rund=25 if asset == "celandine_01" else 0,
                                        fein=(lambda uv: (uv[:, 0] > 0.45) & (uv[:, 1] > 0.6)) if asset == "dandelion_01" else
                                        (lambda uv: t._bild(rand, uv) > 0.5) if asset == "fern_02" else None), tex)
    immergruen()
    blaetter()


def immergruen():
    """Immergrün mit Blüten, ein Farbtupfer am Bach und am Fels."""
    S = b.load("periwinkle_plant")
    al, no = t.lies_blattbilder(os.path.join(b.SRC, "periwinkle_plant"))
    for n, k, g in zip("ABC", ("02", "05", "06"), (1.5, 2.2, 2.6)):
        schreiben("SM_Immergruen_" + n, t.echtes_blatt(groesse(S["periwinkle_plant_%s_LOD0" % k], g, True, 0.02), al, no, 1, 0.008), "immergruen")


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
    for teil in (laeusepflanze, felsen, felsbilder, stamm, baeume, graeser, kraeuter, aeste, immergruen, blaetter):
        if teil.__name__ in nur or not nur and teil not in (felsbilder, immergruen, blaetter):
            teil()
    p = os.path.join(b.OUT, "deko.json")
    alles = json.load(open(p, encoding="utf-8"))
    alles.update(fertig)
    json.dump(alles, open(p, "w", encoding="utf-8"), indent=1, sort_keys=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
