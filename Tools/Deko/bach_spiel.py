# -*- coding: utf-8 -*-
"""Der Bach mit genau den Formen aus dem Spiel (Blender Cycles): python3 bach_spiel.py AUSGABE [bach|fall|ufer|ganz ...] [--breite 900] [--proben 40]
Vorher: felsfall.py, bach_backen.py, backen.py und build/dekoszene out/spiel. Zeigt Lage, Ufer, Kiesel, Moos und Felsstufe;
das Wasser selbst zeichnet im Spiel BACH_HLSL (ae_deko.py, Vorschau: bach_wasser.js), hier steht Glas über dem gerechneten Grund."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
arg = sys.argv[1:]


def opt(name, d):
    if name in arg:
        i = arg.index(name)
        v = arg[i + 1]
        del arg[i:i + 2]
        return type(d)(v)
    return d


DRAUSSEN, DREH, HELL = opt("--draussen", 0), opt("--dreh", 0.0), opt("--hell", 0.0)
ALLE = opt("--alle", 0)                                   # auch das Feld vor der Scheibe zeigen (Blick von oben)
WANDSEITE = opt("--wandseite", 3)                          # Schnittseite zur Kamera: 0 links, 1 rechts, 2 hinten, 3 vorn
BR, PR, SZ = opt("--breite", 900), opt("--proben", 40), opt("--szene", os.path.join(HERE, "out", "spiel"))
ZIEL, WAS = os.path.abspath(arg[0]), arg[1:] or ["bach"]
sys.argv = ["bild.py", ZIEL, "x", "--szene", SZ]
quell = open(os.path.join(HERE, "bild.py"), encoding="utf-8").read().replace(', ("3", "Wasser", "felsen")', ",")
kopf, schluss = quell.split('cam = bpy.data.cameras.new("c")')
g = {"__name__": "bild", "__file__": os.path.join(HERE, "bild.py")}
exec(compile(kopf, "bild.py", "exec"), g)
import bpy  # noqa: E402
import numpy as np  # noqa: E402

sc, Mat, S = g["sc"], g["Mat"], g["S"]


def lade(n, k, t=np.float32, was="bach"):
    return np.fromfile(os.path.join(SZ, "%s_%s.bin" % (was, n)), t).reshape(-1, k)


def neu(name, v, f, mat, farbe=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(np.asarray(v, float).tolist(), [], np.asarray(f, int).tolist())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    if farbe is not None:
        a = me.color_attributes.new("Sauber", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", farbe.astype(np.float32).ravel())
    me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    return o


def wasser(name, rau, bump):
    m = Mat(name)
    m.b.inputs["Base Color"].default_value = (.95, .98, .96, 1)
    m.b.inputs["Roughness"].default_value, m.b.inputs["IOR"].default_value = rau, 1.333
    m.b.inputs["Transmission Weight"].default_value = 1
    no = m.n("ShaderNodeTexNoise")
    m.link(m.n("ShaderNodeNewGeometry").outputs["Position"], no.inputs[0])
    no.inputs[2].default_value = 5
    bu = m.n("ShaderNodeBump")
    bu.inputs[0].default_value, bu.inputs[1].default_value = bump, .02
    m.link(no.outputs[0], bu.inputs["Height"])
    m.link(bu.outputs[0], m.b.inputs["Normal"])
    lp, tr, mx = m.n("ShaderNodeLightPath"), m.n("ShaderNodeBsdfTransparent"), m.n("ShaderNodeMixShader")
    m.link(lp.outputs["Is Shadow Ray"], mx.inputs[0])
    m.link(m.b.outputs[0], mx.inputs[1])
    m.link(tr.outputs[0], mx.inputs[2])
    m.link(mx.outputs[0], next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
    return m.m


p, tief, tri = lade("p", 3)[:, [0, 2, 1]], lade("t", 2), lade("i", 3, np.int32)
neu("wasser", p, tri, wasser("w1", .02, .3))
grund = p.copy()
grund[:, 2] -= tief[:, 0] + .03
bett = Mat("bett")                                       # brauner Kiesgrund, kein Moosgrün: das echte Bett rechnet erst BACH_HLSL
bett.b.inputs["Base Color"].default_value, bett.b.inputs["Roughness"].default_value = (.060, .044, .028, 1), .9
neu("grund", grund, tri, bett.m)
if ALLE and os.path.exists(os.path.join(SZ, "ulauf_p.bin")):          # der Bach vor der Scheibe
    lp, lt, li = lade("p", 3, was="ulauf")[:, [0, 2, 1]], lade("t", 2, was="ulauf"), lade("i", 3, np.int32, "ulauf")
    neu("wasser2", lp, li, bpy.data.materials["w1"])
    lp = lp.copy()
    lp[:, 2] -= lt[:, 0] + .03
    neu("grund2", lp, li, bett.m)
b = S["bach"]
null = np.array([b[0], b[2], b[1]])
q = np.load(os.path.join(HERE, "out", "bach", "stufe.npz"))
glb = os.path.join(g["ROH"], "Deko", "SM_Bachfels.glb")
vorher = set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=glb)
for o in set(bpy.data.objects) - vorher:                 # Achsen zurückdrehen, Eckenfarben und Bildkoordinaten bleiben
    if o.type == "MESH":
        me = o.data
        w = 100 * np.array([o.matrix_world @ v.co for v in me.vertices])[:, [1, 0, 2]] * [-1, 1, 1] + null
        o.parent, o.matrix_world = None, __import__("mathutils").Matrix()
        me.vertices.foreach_set("co", w.astype(np.float32).ravel())
        me.materials.clear()
        me.materials.append(g["biotop_mat"]("wand"))
fall = wasser("w2", .03, .5)                              # dazu Luft im Wasser: helle Strähnen wie FALL_HLSL, am Ablauf entlang gestreckt
t = fall.node_tree
N = t.nodes.new
at, le, no, ma, mi, we = N("ShaderNodeAttribute"), N("ShaderNodeAttribute"), N("ShaderNodeTexNoise"), N("ShaderNodeMath"), N("ShaderNodeMixShader"), N("ShaderNodeBsdfPrincipled")
at.attribute_name, le.attribute_name = "Lauf", "Luft"
no.inputs["Scale"].default_value, no.inputs["Detail"].default_value = 1, 2.2
t.links.new(at.outputs["Vector"], no.inputs[0])
ma.operation = "MULTIPLY_ADD"
ma.inputs[1].default_value = 1
t.links.new(no.outputs[0], ma.inputs[0])
t.links.new(le.outputs["Fac"], ma.inputs[2])
be = N("ShaderNodeMapRange")
be.interpolation_type = "SMOOTHSTEP"
be.inputs[1].default_value, be.inputs[2].default_value, be.inputs[4].default_value = .70, 1.12, .80
t.links.new(ma.outputs[0], be.inputs[0])
we.inputs["Base Color"].default_value, we.inputs["Roughness"].default_value = (.72, .75, .75, 1), .35
aus = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL")
t.links.new(be.outputs[0], mi.inputs[0])
t.links.new(aus.inputs[0].links[0].from_socket, mi.inputs[1])
t.links.new(we.outputs[0], mi.inputs[2])
t.links.new(mi.outputs[0], aus.inputs[0])
haut_ = q["wd"][q["wf"]][:, :, 4].min(1) >= 0                                            # ohne die Gischt: die rechnet erst FALL_HLSL
o = neu("fall", q["wv"] + null, q["wf"][haut_], fall)
a = o.data.attributes.new("Lauf", "FLOAT_VECTOR", "POINT")
a.data.foreach_set("vector", np.c_[q["wd"][:, 3] * 8.5, q["wd"][:, 4] * 24, q["wd"][:, 3] * 0].astype(np.float32).ravel())
a = o.data.attributes.new("Luft", "FLOAT", "POINT")
a.data.foreach_set("value", (q["wd"][:, 1] * .62 - .25 * (1 - q["wd"][:, 0])).astype(np.float32))
z0 = b[1]
sicht = ", ".join('"%s": ((%g, %g, %g), (%g, %g, %g), %g, %g)' % (n, *(np.array(o) + (0, 0, z0)), *(np.array(z) + (0, 0, z0)), f, a) for n, o, z, f, a in (
    ("bach", (9.3, -7.4, 5.0), (6.6, 1.0, .5), 38, .66), ("fall", (5.7, -.9, 2.4), (7.5, 3.6, 1.2), 40, .75),
    ("ufer", (4.6, -1.6, 1.6), (6.3, .3, 0), 45, .62), ("ganz", (-7, -24, 13), (1.2, -.2, .3), 42, .62), ("oben", (5.8, -.8, 16), (5.8, -.2, 0), 50, 1.1), ("tuempel", (4.9, -8.2, 2.6), (7.3, -3.6, 0), 42, .62),
    ("auslauf", (1.0, -15.5, 12.0), (5.6, -9.0, 0), 42, .7), ("auslauf_nah", (5.2, -9.2, 3.2), (7.4, -5.6, 0), 40, .66),
    # Prüfbilder "wie draußen": auf Augenhöhe im Biotop
    ("d_fels", (-3.4, -5.2, 2.2), (-5.4, 2.0, 1.5), 34, .66), ("d_stein", (-3.0, -1.6, 1.7), (-5.0, 1.8, 1.5), 50, .66), ("d_kiefer", (-5.8, -3.6, 2.6), (-8.0, 4.0, 2.9), 38, 1.0),
    ("d_huegel", (-1.6, -8.5, 7.5), (-.9, -.6, .3), 40, .5625), ("d_farn", (9.0, -1.6, 2.6), (12.4, 1.9, 1.0), 38, .5625), ("d_stamm", (-1.3, .2, 1.8), (-.2, 3.0, .3), 38, .5625),
    ("d_ecke", (-17, -21, 5), (3, -5, -4), 34, .5625), ("d_wand", (6, -17, -3), (6, -6, -5), 40, .5625),
    ("d_start", (0, -44, 7), (0, 0, -6.5), 27, .5625), ("d_seite", (-44, 0, 7), (0, 0, -6.5), 27, .5625), ("d_hinten", (0, 44, 7), (0, 0, -6.5), 27, .5625), ("d_oben", (0, -.6, 46), (0, 0, 0), 36, .5625),
    ("d_kante", (0.5, -12.5, 2.6), (-0.8, -5.6, -.3), 40, .56), ("d_gras", (-5.0, -5.2, 1.2), (-8.2, -2.2, .8), 42, .66), ("d_boden", (0.4, -5.0, 1.5), (-1.6, -.4, 0), 42, .66), ("d_moos", (-2.4, -2.4, 1.0), (-3.7, .4, .15), 50, .66),
    ("d_bach", (3.6, -5.6, 1.9), (7.2, 2.0, .5), 34, .66), ("d_kraut", (.8, 1.6, 1.2), (-.6, 5.0, .9), 40, .66)))
schluss = 'cam = bpy.data.cameras.new("c")' + schluss.replace("sc.render.engine =", "VIEWS.update({" + sicht + "})\nsc.render.engine =", 1).replace("+ hoch", "")
if DRAUSSEN:
    g["DREH"], g["WANDSEITE"] = DREH, WANDSEITE
    g["ALLE_FELDER"] = bool(ALLE)
    exec(compile(open(os.path.join(HERE, "draussen.py"), encoding="utf-8").read(), "draussen.py", "exec"), g)
g.update(HELL=HELL, WANT=WAS, OUT=ZIEL, BREITE=BR, PROBEN=PR)
exec(compile(schluss, "bild.py", "exec"), g)
