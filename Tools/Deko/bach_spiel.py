# -*- coding: utf-8 -*-
"""Der Bach mit genau den Formen aus dem Spiel (Blender Cycles): python3 bach_spiel.py AUSGABE [bach|fall|ufer|ganz ...] [--breite 900] [--proben 40]
Vorher: bach.py stufe, bach_backen.py, backen.py und build/dekoszene out/spiel. Zeigt Lage, Ufer, Kiesel, Moos und Felsstufe;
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


def lade(n, k, t=np.float32):
    return np.fromfile(os.path.join(SZ, "bach_%s.bin" % n), t).reshape(-1, k)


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
neu("grund", grund, tri, g["stein_mat"]("krume", True))
b = S["bach"]
null = np.array([b[0], b[2], b[1]])
q = np.load(os.path.join(HERE, "out", "bach", "stufe.npz"))
glb = os.path.join(g["ROH"], "Deko", "SM_Bachfels.glb")
vorher = set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=glb)
for o in set(bpy.data.objects) - vorher:                 # Eckenfarben (nass, sauber) aus der fertigen Datei
    if o.type == "MESH":
        me = o.data
        ca = me.color_attributes[0]
        c = np.empty(len(ca.data) * 4, np.float32)
        ca.data.foreach_get("color", c)
        c = c.reshape(-1, 4)
        vi = np.arange(len(me.vertices))
        if ca.domain == "CORNER":
            li = np.empty(len(me.loops), int)
            me.loops.foreach_get("vertex_index", li)
            cc = np.ones((len(me.vertices), 4), np.float32)
            cc[li] = c
            c = cc
        co_ = np.empty(len(vi) * 3)
        me.vertices.foreach_get("co", co_)
        co_ = co_.reshape(-1, 3)
        from scipy.spatial import cKDTree
        w = 100 * np.array([o.matrix_world @ v.co for v in me.vertices])[:, [1, 0, 2]]
        _, i = cKDTree(w).query(q["fv"])
        FARBE = c[i]
    bpy.data.objects.remove(o)
neu("fels", q["fv"] + null, q["ff"], g["stein_mat"]("bachfels", True), FARBE)
fall = wasser("w2", .03, .5)                              # dazu Luft im Wasser: helle Strähnen wie FALL_HLSL, am Ablauf entlang gestreckt
t = fall.node_tree
N = t.nodes.new
at, le, no, ma, mi, we = N("ShaderNodeAttribute"), N("ShaderNodeAttribute"), N("ShaderNodeTexNoise"), N("ShaderNodeMath"), N("ShaderNodeMixShader"), N("ShaderNodeBsdfPrincipled")
at.attribute_name, le.attribute_name = "Lauf", "Luft"
no.inputs["Scale"].default_value, no.inputs["Detail"].default_value = 1, 5
t.links.new(at.outputs["Vector"], no.inputs[0])
ma.operation = "MULTIPLY_ADD"
ma.inputs[1].default_value = 1
t.links.new(no.outputs[0], ma.inputs[0])
t.links.new(le.outputs["Fac"], ma.inputs[2])
be = N("ShaderNodeMapRange")
be.interpolation_type = "SMOOTHSTEP"
be.inputs[1].default_value, be.inputs[2].default_value, be.inputs[4].default_value = .78, 1.12, .85
t.links.new(ma.outputs[0], be.inputs[0])
we.inputs["Base Color"].default_value, we.inputs["Roughness"].default_value = (.72, .75, .75, 1), .35
aus = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL")
t.links.new(be.outputs[0], mi.inputs[0])
t.links.new(aus.inputs[0].links[0].from_socket, mi.inputs[1])
t.links.new(we.outputs[0], mi.inputs[2])
t.links.new(mi.outputs[0], aus.inputs[0])
o = neu("fall", q["wv"] + null, q["wf"], fall)
a = o.data.attributes.new("Lauf", "FLOAT_VECTOR", "POINT")
a.data.foreach_set("vector", np.c_[q["wd"][:, 3] * 14, q["wd"][:, 4] * 28, q["wd"][:, 3] * 0].astype(np.float32).ravel())
a = o.data.attributes.new("Luft", "FLOAT", "POINT")
a.data.foreach_set("value", (q["wd"][:, 1] * .62).astype(np.float32))
z0 = b[1]
sicht = ", ".join('"%s": ((%g, %g, %g), (%g, %g, %g), %g, %g)' % (n, *(np.array(o) + (0, 0, z0)), *(np.array(z) + (0, 0, z0)), f, a) for n, o, z, f, a in (
    ("bach", (9.3, -7.4, 5.0), (6.6, 1.0, .5), 38, .66), ("fall", (5.7, -.9, 2.4), (7.5, 3.6, 1.2), 40, .75),
    ("ufer", (4.6, -1.6, 1.6), (6.3, .3, 0), 45, .62), ("ganz", (-7, -24, 13), (1.2, -.2, .3), 42, .62), ("oben", (5.8, -.8, 16), (5.8, -.2, 0), 50, 1.1), ("tuempel", (4.9, -8.2, 2.6), (7.3, -3.6, 0), 42, .62)))
schluss = 'cam = bpy.data.cameras.new("c")' + schluss.replace("sc.render.engine =", "VIEWS.update({" + sicht + "})\nsc.render.engine =", 1).replace("+ hoch", "")
g.update(WANT=WAS, OUT=ZIEL, BREITE=BR, PROBEN=PR)
exec(compile(schluss, "bild.py", "exec"), g)
