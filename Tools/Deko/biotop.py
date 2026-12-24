# -*- coding: utf-8 -*-
"""Gesamtentwurf „ein Stück Natur im Zimmer“. Läuft in bild.py:
bild.py AUSGABE ganz --extra biotop.py[,bach.py]
Eine Gesteinsart, wenige Pflanzenarten, eine freie Mitte für das Nest. Maße: 1 = 1 cm, x rechts, y hinten."""
from mathutils import noise as _noise
sys.path.insert(0, HERE)
import tiefe
from mathutils.bvhtree import BVHTree as _Baum


def noise_(x, y):
    return _noise.noise(Vector((x * 0.55, y * 0.55, 4.2)))

QU = os.path.join(HERE, "quellen")
WEG = ("SM_Stein_", "SM_Calathea", "SM_Klee", "SM_Farn", "SM_Blattpflanze", "SM_Rinde", "SM_Zweig", "SM_Kies", "SM_Korn")
for _o in list(sc.objects):
    n = _o.data.name.replace("V_", "") if _o.type == "MESH" else ""
    if n.startswith(WEG) or n.startswith(("SM_Schale_Wasser", "SM_Spiegel_Wasser")):
        bpy.data.objects.remove(_o)


def _scan(asset, laub=0.0, satt=(1, 1, 1), rau=None):
    """Alle Teile eines Scans, jedes in seiner Mitte, Fuß bei 0, mit Originalfarben. Maße in Metern des Scans."""
    vor = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(QU, asset, asset + ".gltf"))
    teile = {}
    for o in set(bpy.data.objects) - vor:
        if o.type == "MESH":
            m = o.data
            m.transform(o.matrix_world)
            c = coords(m)
            f = c[:, 2] < c[:, 2].min() + 0.06 * np.ptp(c[:, 2])
            m.transform(Matrix.Translation((-c[f, 0].mean(), -c[f, 1].mean(), -c[:, 2].min())))
            teile[o.name] = m
        bpy.data.objects.remove(o)
    ap = os.path.join(QU, asset, "alpha.png")
    for mat in {x for m in teile.values() for x in m.materials if x}:
        t = mat.node_tree
        b = next((n for n in t.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if not b:
            continue
        f = b.inputs["Base Color"].links[0].from_socket
        mu = t.nodes.new("ShaderNodeMix")
        mu.data_type, mu.blend_type = "RGBA", "MULTIPLY"
        mu.inputs[0].default_value = 1
        mu.inputs[7].default_value = (*satt, 1)
        t.links.new(f, mu.inputs[6])
        t.links.new(mu.outputs[2], b.inputs["Base Color"])
        if rau:
            for l in list(b.inputs["Roughness"].links):
                t.links.remove(l)
            b.inputs["Roughness"].default_value = rau
        if laub:
            tr, mx, tp, m2 = (t.nodes.new("ShaderNode" + x) for x in ("BsdfTranslucent", "MixShader", "BsdfTransparent", "MixShader"))
            hell = t.nodes.new("ShaderNodeMix")
            hell.data_type, hell.blend_type = "RGBA", "MULTIPLY"
            hell.inputs[0].default_value = 1
            hell.inputs[7].default_value = (1.25, 1.35, 0.55, 1)
            t.links.new(mu.outputs[2], hell.inputs[6])
            t.links.new(hell.outputs[2], tr.inputs[0])
            mx.inputs[0].default_value = laub
            for l in list(b.inputs["Alpha"].links):
                t.links.remove(l)
            b.inputs["Alpha"].default_value = 1
            t.links.new(b.outputs[0], mx.inputs[1])
            t.links.new(tr.outputs[0], mx.inputs[2])
            aus = mx.outputs[0]
            if os.path.exists(ap):
                al = t.nodes.new("ShaderNodeTexImage")
                al.image = img(ap, True)
                t.links.new(al.outputs[0], m2.inputs[0])
                t.links.new(tp.outputs[0], m2.inputs[1])
                t.links.new(aus, m2.inputs[2])
                aus = m2.outputs[0]
            t.links.new(aus, next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
    return teile


_sand = next(o for o in sc.objects if o.data and o.data.name.startswith("sand"))
_baum = _Baum.FromPolygons([tuple(v.co) for v in _sand.data.vertices], [tuple(p.vertices) for p in _sand.data.polygons])
_fels = []


def boden(x, y):
    p = _baum.ray_cast(Vector((x, y, 40)), Vector((0, 0, -1)))[0]
    return p.z if p else S["erde"]


def stelle(me, x, y, gross, dreh, tief=0.0, kipp=(0, 0), hoehe=False, name=None):
    """gross: größte Breite in cm (hoehe=True: Höhe). tief: Anteil der Höhe unter der Erde."""
    c = coords(me)
    d = np.ptp(c, axis=0)
    s = gross / (d[2] if hoehe else d[:2].max())
    z = boden(x, y) - tief * d[2] * s
    mw = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(dreh), 4, "Z") @ Matrix.Rotation(math.radians(kipp[0]), 4, "X") @ Matrix.Rotation(math.radians(kipp[1]), 4, "Y") @ Matrix.Scale(s, 4)
    m2, w2 = pressed(me, mw)
    o = bpy.data.objects.new("bio_" + (name or me.name), m2)
    o.matrix_world = w2
    sc.collection.objects.link(o)
    return o


_g = np.random.default_rng(24)


def felsmaterial(teile):
    """Zum Foto: Schatten aus "Spalt", feines Korn, Flechten und Moosanflug auf den flachen Stellen."""
    for mat in {x for m in teile.values() for x in m.materials if x}:
        t = mat.node_tree
        N_, L_ = t.nodes.new, t.links.new
        b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
        geo = N_("ShaderNodeNewGeometry")

        def rausch(gross, fein, a, e):
            n, r = N_("ShaderNodeTexNoise"), N_("ShaderNodeMapRange")
            L_(geo.outputs["Position"], n.inputs[0])
            n.inputs[2].default_value, n.inputs[3].default_value = gross, fein
            L_(n.outputs[0], r.inputs[0])
            r.inputs[1].default_value, r.inputs[2].default_value = a, e
            return r.outputs[0]

        def mische(art, f, x, y):
            m = N_("ShaderNodeMix")
            m.data_type, m.blend_type = "RGBA", art
            for k, v in ((0, f), (6, x), (7, y)):
                if isinstance(v, (float, tuple)):
                    m.inputs[k].default_value = v
                else:
                    L_(v, m.inputs[k])
            return m.outputs[2]

        def rechne(op, x, y):
            m = N_("ShaderNodeMath")
            m.operation = op
            for k, v in enumerate((x, y)):
                if isinstance(v, float):
                    m.inputs[k].default_value = v
                else:
                    L_(v, m.inputs[k])
            return m.outputs[0]
        c = b.inputs["Base Color"].links[0].from_socket
        korn = rausch(38.0, 6.0, 0.3, 0.7)
        c = mische("MULTIPLY", 0.75, c, mische("MIX", korn, (0.45, 0.43, 0.41, 1.0), (1.45, 1.43, 1.40, 1.0)))
        flechte = rechne("MULTIPLY", rausch(2.3, 9.0, 0.56, 0.62), rausch(17.0, 4.0, 0.40, 0.55))
        c = mische("MIX", rechne("MULTIPLY", flechte, 0.55), c, (0.33, 0.35, 0.25, 1.0))
        sx = N_("ShaderNodeSeparateXYZ")
        L_(geo.outputs["Normal"], sx.inputs[0])
        sp = N_("ShaderNodeAttribute")
        sp.attribute_name = "Spalt"
        gruen = rechne("MULTIPLY", rausch(1.1, 8.0, 0.50, 0.62), rechne("MAXIMUM", sx.outputs[2], 0.0))
        c = mische("MIX", rechne("MULTIPLY", gruen, 0.6), c, (0.055, 0.075, 0.022, 1.0))
        tief = rechne("POWER", rechne("ADD", rechne("MULTIPLY", sp.outputs[2], 0.8), 0.2), 1.5)
        c = mische("MULTIPLY", 1.0, c, mische("MIX", tief, (0.12, 0.09, 0.07, 1.0), (1.1, 1.1, 1.1, 1.0)))
        L_(c, b.inputs["Base Color"])
        bu = N_("ShaderNodeBump")
        bu.inputs[0].default_value, bu.inputs[1].default_value = 0.8, 0.012
        L_(korn, bu.inputs["Height"])
        if b.inputs["Normal"].links:
            L_(b.inputs["Normal"].links[0].from_socket, bu.inputs["Normal"])
        L_(bu.outputs[0], b.inputs["Normal"])

F1, F2 = _scan("rock_moss_set_01", satt=(0.62, 0.68, 0.74)), _scan("rock_moss_set_02", satt=(0.74, 0.72, 0.68))
felsmaterial(F1)
felsmaterial(F2)
f1 = lambda k: F1["rock_moss_set_01_rock%02d" % k]
f2 = lambda k: F2["rock_moss_set_02_rock%02d" % k]
frei = [(5.15, -1.65, 1.2), (-5.95, -2.15, 1.3), (-1.95, 3.35, 0.5)]        # Schalen, Teller, Läusepflanze (und der Bach, wenn er mitläuft)
# Bachlauf aus bach.py mit freiem Ufer; nichts wächst aus den Felsen am Wasserfall
frei += [(7.6, 4.6, 2.1), (7.4, 2.8, 1.75), (6.9, 1.9, 1.45), (6.5, 1.1, 1.35), (6.3, 0.3, 1.35), (6.4, -0.4, 1.35), (6.8, -1.1, 1.35), (7.3, -1.9, 1.4), (7.6, -2.9, 1.7), (7.5, -4.2, 1.9), (6.6, -5.0, 1.5)]


def platz(x, y, r=0.0):
    return abs(x) < 9.6 and abs(y) < 5.7 and all(math.hypot(x - a, y - b) > c + r for a, b, c in frei)


def setz(teile, x, y, gross, name, tief=0.02, kipp=6, hoehe=False):
    k = sorted(teile)
    stelle(teile[k[_g.integers(len(k))]], x, y, gross, _g.uniform(0, 360), tief, (_g.uniform(-kipp, kipp), _g.uniform(-kipp, kipp)), hoehe, name)


# Hauptgruppe hinten links: ein großer Fels, zwei angelehnte, Brocken davor
FELSEN = [(f1(5), -6.2, 3.0, 6.4, 205, 0.20), (f1(2), -3.6, 4.4, 4.2, 60, 0.28), (f2(9), -8.2, 0.2, 2.9, 110, 0.32),
          (f2(12), -3.7, 0.9, 2.3, 20, 0.35), (f2(10), 2.7, 0.9, 2.1, 75, 0.38), (f2(7), 2.2, 4.4, 3.2, 160, 0.30), (f2(8), -8.9, -4.6, 1.7, 30, 0.35)]
_h = tiefe.hoehenbild(os.path.join(QU, "rock_08", "textures", "rock_08_disp_2k.jpg"))
for i, (m, x, y, g, w, t) in enumerate(FELSEN):         # echtes Relief: Risse, Schichten, Narben; Schatten in den Spalten
    q = m.copy()
    c = coords(q)
    q.transform(Matrix.Scale(g / np.ptp(c, axis=0)[:2].max(), 4))
    n = tiefe.fels(q, _h, 2.6, 260000 if g > 4 else 90000, 0.030 if g > 4 else 0.02, 1.7 + i, 0.8)
    n.materials.append(m.materials[0])
    stelle(n, x, y, g, w, t, name="fels")
rund = [(x, y, 0.36 * g) for _, x, y, g, _, _ in FELSEN]
imfels = lambda x, y: any(math.hypot(x - a, y - b) < r for a, b, r in rund)
for i in range(150):         # Splitt am Fuß der Felsen, zum Rand hin feiner
    a, b, r = rund[_g.integers(len(rund))]
    w, q = _g.uniform(0, 6.28), r * (0.95 + 1.0 * _g.random() ** 1.6)
    x, y = a + q * math.cos(w), b + q * math.sin(w)
    if platz(x, y):
        stelle(f2(7 + i % 7), x, y, 0.16 + 0.75 * _g.random() ** 4, _g.uniform(0, 360), 0.3, (_g.uniform(-25, 25), _g.uniform(-25, 25)), name="splitt")

BAUM, TANNE = _scan("pine_sapling_small", 0.15, (0.8, 0.95, 0.75)), _scan("fir_sapling", 0.2, (0.8, 0.95, 0.7))
stelle(BAUM["pine_sapling_small_b"], -8.0, 4.3, 7.0, 40, 0.01, (3, -4), True, "baum")
stelle(TANNE["fir_sapling_c"], 4.7, 4.6, 4.3, 80, 0.01, (-2, 3), True, "baum")
stelle(BAUM["pine_sapling_small_c"], -4.9, 5.2, 4.6, 170, 0.01, (4, 3), True, "baum")

FARN, KRAUT = _scan("fern_02", 0.35, (0.6, 0.78, 0.5)), _scan("celandine_01", 0.35, (0.6, 0.75, 0.5))
LOEWE = {k: v for k, v in _scan("dandelion_01", 0.35, (0.6, 0.72, 0.5)).items() if k[13] in "cd"}
_gr = _scan("grass_medium_02", 0.4, (0.66, 0.86, 0.45))
HOCH, KURZ = {k: v for k, v in _gr.items() if k[-1] in "de"}, {k: v for k, v in _gr.items() if k[-1] in "abc"}
RASEN = {k: v for k, v in _scan("grass_medium_01", 0.4, (0.70, 0.88, 0.50)).items() if "tiny" in k or "small" in k or "mid" in k}
for x, y, g in ((-9.0, 2.0, 4.0), (-2.6, 5.1, 3.6), (0.0, 4.8, 3.4), (5.7, 5.0, 3.6), (9.3, 2.6, 2.8), (-7.2, 5.3, 3.8), (8.9, 0.6, 3.0)):
    setz(FARN, x, y, g, "farn")
for x, y, h in ((0.9, 5.2, 4.8), (3.6, 5.3, 4.2), (-5.9, 5.4, 4.2), (-9.3, -1.0, 3.2), (9.3, -1.2, 3.4), (-1.0, 5.3, 4.0), (5.2, 5.5, 3.6)):
    setz(HOCH, x, y, h, "gras", hoehe=True)
# Grasnarbe: dicht hinten und an den Seiten, läuft zur freien Mitte aus; nie auf Stein
for i in range(1500):
    x, y = _g.uniform(-9.6, 9.6), _g.uniform(-5.7, 5.7)
    mitte = math.hypot((x + 0.3) / 6.4, (y + 2.4) / 4.6)
    fleck = noise_(x, y)
    if _g.random() > max(0.0, min(1.0, (mitte - 0.85) * 2.2 + fleck * 1.3)) or not platz(x, y, -0.25) or imfels(x, y):
        continue
    z = _g.random()
    if x > 4.6 and 0.70 <= z < 0.86:         # am Bach bleibt das Gras kurz
        z = 0.1
    if z < 0.70:
        setz(RASEN, x, y, _g.uniform(0.9, 1.9), "gras", kipp=14, hoehe=True)
    elif z < 0.86:
        setz(KURZ, x, y, _g.uniform(1.3, 2.6), "gras", kipp=10, hoehe=True)
    elif z < 0.95:
        setz(KRAUT, x, y, _g.uniform(1.0, 2.1), "kraut")
    else:
        setz(LOEWE, x, y, _g.uniform(1.0, 1.7), "kraut")
AST = _scan("dry_branches_medium_01", satt=(0.62, 0.55, 0.48))
ak = sorted(AST)
stelle(AST[ak[0]], -2.4, -0.4, 6.6, 25, 0.12, name="ast")
stelle(AST[ak[-1]], 3.2, 2.9, 4.0, 110, 0.12, name="ast")
# Moos, Laub und Krumen gibt es schon: mehr Moos an die Felsfüße und in die Ritzen
MOOS = [bpy.data.meshes["V_SM_Polster_" + k] for k in "ABCD"]
for i in range(150):
    a, b, r = rund[_g.integers(len(rund))]
    w, q = _g.uniform(0, 6.28), r * _g.uniform(0.85, 1.5)
    x, y = a + q * math.cos(w), b + q * math.sin(w)
    if platz(x, y, -0.2):
        stelle(MOOS[i % 4], x, y, _g.uniform(0.7, 1.9), _g.uniform(0, 360), 0.05, name="moos")


# ---- Luftzug für ein Probevideo (bild.py --film N): Böen wandern von rechts nach links, jede Pflanze zittert etwas eigen
WIND = [(o, o.matrix_world.copy(), _g.uniform(0, 6.28), {"gras": 7.0, "farn": 4.0, "kraut": 5.0, "baum": 2.2, "moos": 0.0}.get(o.name.split("_")[1].split(".")[0], 0.0))
        for o in sc.objects if o.name.startswith("bio_")]


def wind(t):
    """t: 0..1 über die ganze Schleife."""
    p = 2 * math.pi * t
    for o, m, z, a in WIND:
        if not a:
            continue
        x, y = m.translation.x, m.translation.y
        w = 0.22 * x + 0.10 * y
        boe = 0.5 + 0.32 * math.sin(p + w) + 0.18 * math.sin(2 * p + 1.7 * w + 1.0)
        neig = a * (0.15 + 0.85 * boe * boe) + a * 0.16 * (0.3 + boe) * math.sin((5 + int(z * 10) % 4) * p + z)
        quer = a * 0.18 * (0.3 + boe) * math.sin((3 + int(z * 7) % 4) * p + 2 * z)
        r = Matrix.Rotation(math.radians(-neig), 4, "Y") @ Matrix.Rotation(math.radians(quer), 4, "X")
        f = Matrix.Translation(m.translation)
        o.matrix_world = f @ r @ f.inverted() @ m
