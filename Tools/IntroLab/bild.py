# -*- coding: utf-8 -*-
"""Vorschaubilder des Spielstarts ohne Unreal (Blender Cycles), braucht nur die Rohdaten im Repo (pip install bpy numpy pillow).
  build/introlab out wiese; build/introlab out film 6 18; python3 bild.py ZIEL out/bild_6.json out/bild_18.json [--breite 960] [--proben 48]
  build/introlab out glas 30;  python3 bild.py ZIEL out/glas_30.json      (Reagenzglas auf Holz statt Wiese)
  Ganzer Film: introlab mit allen Sekunden (i/12), je Szene vier Prozesse mit --breite 640 --proben 4 --faeden 1 --teil 0..3 --teile 4,
  dann film.py (rund 90 min auf 4 Kernen; vorhandene Bilder werden übersprungen)"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROH = os.path.normpath(os.path.join(HERE, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten"))
args = sys.argv[1:]


def opt(name, default):
    if name in args:
        i = args.index(name)
        v = args[i + 1]
        del args[i:i + 2]
        return type(default)(v)
    return default


BREITE, PROBEN = opt("--breite", 960), opt("--proben", 48)
TEIL, TEILE = opt("--teil", 0), opt("--teile", 1)     # nur jedes TEILE-te Bild ab TEIL rechnen
FAEDEN = opt("--faeden", 0)          # > 0: mehrere Prozesse nebeneinander; lässt weg, was keines der Bilder zeigt
ZIEL, BILDER = args[0], args[1:]
OUT = os.path.dirname(os.path.abspath(BILDER[0]))
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
S = json.load(open(os.path.join(OUT, "wiese.json")))
GLAS = os.path.basename(BILDER[0]).startswith("glas")


def B(p):                # Sim (x rechts, y oben, z hinten) -> Blender (x, y hinten, z oben)
    return Vector((p[0], p[2], p[1]))


def img(path, data):
    im = bpy.data.images.load(path, check_existing=True)
    im.colorspace_settings.name = "Non-Color" if data else "sRGB"
    return im


class Mat:
    def __init__(self, name):
        self.m = bpy.data.materials.new(name)
        self.m.use_nodes = True
        self.t = self.m.node_tree
        self.b = next(n for n in self.t.nodes if n.type == "BSDF_PRINCIPLED")

    def n(self, typ, **kw):
        x = self.t.nodes.new(typ)
        for k, v in kw.items():
            setattr(x, k, v)
        return x

    def link(self, a, b):
        self.t.links.new(a, b)

    def tex(self, path, data, vec=None):
        x = self.n("ShaderNodeTexImage", image=img(path, data))
        if vec is not None:
            x.projection, x.projection_blend = "BOX", 0.3
            self.link(vec, x.inputs[0])
        return x.outputs[0]

    def mul(self, a, b):
        x = self.n("ShaderNodeMix", data_type="RGBA", blend_type="MULTIPLY")
        x.inputs[0].default_value = 1.0
        for i, v in ((6, a), (7, b)):
            if isinstance(v, tuple):
                x.inputs[i].default_value = (*v, 1)
            else:
                self.link(v, x.inputs[i])
        return x.outputs[2]

    def cust(self, name):
        return self.n("ShaderNodeAttribute", attribute_type="INSTANCER", attribute_name=name).outputs["Fac"]


def pbr(name, folder, tex, leaf, tint=(1, 1, 1), moos=False):
    m = Mat(name)
    p = os.path.join(ROH, folder, "T_Deko_" + tex + "_")
    col = m.mul(m.tex(p + "farbe.jpg", False), tint)
    if moos:
        col = m.mul(col, m.n("ShaderNodeVertexColor").outputs[0])
    m.link(col, m.b.inputs["Base Color"])
    ma = m.n("ShaderNodeSeparateColor")
    m.link(m.tex(p + "maske.jpg", True), ma.inputs[0])
    m.link(ma.outputs[1], m.b.inputs["Roughness"])
    nm = m.n("ShaderNodeNormalMap")
    m.link(m.tex(p + "normal.jpg", True), nm.inputs[1])
    m.link(nm.outputs[0], m.b.inputs["Normal"])
    m.b.inputs["Specular IOR Level"].default_value = 0.35
    if leaf:
        out = next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL")
        tr, mx, tp, cut = m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader"), m.n("ShaderNodeBsdfTransparent"), m.n("ShaderNodeMixShader")
        m.link(m.mul(col, (1.0, 1.15, 0.45)), tr.inputs[0])
        mx.inputs[0].default_value = 0.4
        m.link(m.b.outputs[0], mx.inputs[1])
        m.link(tr.outputs[0], mx.inputs[2])
        st = m.n("ShaderNodeMath", operation="GREATER_THAN")
        m.link(ma.outputs[2], st.inputs[0])
        st.inputs[1].default_value = 0.4
        m.link(st.outputs[0], cut.inputs[0])
        m.link(tp.outputs[0], cut.inputs[1])
        m.link(mx.outputs[0], cut.inputs[2])
        m.link(cut.outputs[0], out.inputs[0])
    return m.m


def stein(name, foto, tile, col, rough):
    """dreiseitig projiziertes Foto (Mittel 0,35), wie STEIN_HLSL"""
    m = Mat(name)
    geo = m.n("ShaderNodeNewGeometry").outputs["Position"]
    p = os.path.join(ROH, "Deko", foto + "_")
    lum = None
    for t in (tile, tile / 4.3):
        v = m.n("ShaderNodeVectorMath", operation="SCALE")
        m.link(geo, v.inputs[0])
        v.inputs["Scale"].default_value = 1.0 / t
        q = m.mul(m.tex(p + "farbe.jpg", False, v.outputs[0]), (2.857, 2.857, 2.857))
        lum = q if lum is None else m.mul(lum, q)
    m.link(m.mul(lum, col), m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = rough
    m.b.inputs["Specular IOR Level"].default_value = 0.3
    bump = m.n("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.7
    bump.inputs["Distance"].default_value = 0.03
    m.link(lum, bump.inputs["Height"])
    m.link(bump.outputs[0], m.b.inputs["Normal"])
    return m.m


def simple(name, col, rough, **kw):
    m = Mat(name)
    m.b.inputs["Base Color"].default_value = (*col, 1)
    m.b.inputs["Roughness"].default_value = rough
    for k, v in kw.items():
        m.b.inputs[k.replace("_", " ")].default_value = v
    return m.m


def read(name):
    b = open(os.path.join(OUT, name), "rb").read()
    nv, ni = np.frombuffer(b, np.int32, 2)
    o = 8
    r = []
    for k in (3, 3, 2, 4):
        r.append(np.frombuffer(b, np.float32, nv * k, o).reshape(-1, k))
        o += nv * k * 4
    return r + [np.frombuffer(b, np.int32, ni, o).reshape(-1, 3)]


def mesh(name, file, mat):
    P, N, UV, C, T = read(file)
    T = T[:, ::-1]                       # Achsentausch spiegelt: Umlaufsinn drehen
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(P))
    me.vertices.foreach_set("co", P[:, [0, 2, 1]].ravel())
    me.loops.add(len(T) * 3)
    me.loops.foreach_set("vertex_index", np.ascontiguousarray(T).ravel())
    me.polygons.add(len(T))
    me.polygons.foreach_set("loop_start", np.arange(len(T)) * 3)
    me.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
    uv = me.uv_layers.new(name="UVMap")
    uv.data.foreach_set("uv", UV[T.ravel()].ravel())
    c = me.color_attributes.new("Maske", "FLOAT_COLOR", "POINT")
    c.data.foreach_set("color", C.ravel())
    me.update()
    me.normals_split_custom_set_from_vertices(N[:, [0, 2, 1]].tolist())
    me.materials.append(mat)
    return me


def add(me, mw=None):
    o = bpy.data.objects.new(me.name, me)
    if mw is not None:
        o.matrix_world = mw
    sc.collection.objects.link(o)
    return o


def scatter(me, mats, data=None):
    """viele Kopien mit eigener Matrix"""
    r = []
    for i, mw in enumerate(mats):
        o = add(me, mw)
        if data is not None:
            for k in range(4):
                o["d%d" % k] = float(data[i][k])
        r.append(o)
    return r


# ---- Ameisen-Materialien (vereinfacht nach ae_materialien_ameisen.py)
def panzer():
    m = Mat("panzer")
    vc = m.n("ShaderNodeVertexColor").outputs[0]
    s = m.n("ShaderNodeSeparateColor")
    m.link(vc, s.inputs[0])
    mx = m.n("ShaderNodeMix", data_type="RGBA")
    m.link(s.outputs[0], mx.inputs[0])
    mx.inputs[6].default_value = (0.022, 0.013, 0.009, 1)
    mx.inputs[7].default_value = (0.16, 0.09, 0.04, 1)
    m.link(mx.outputs[2], m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = 0.34
    m.b.inputs["Sheen Weight"].default_value = 0.25
    m.b.inputs["Sheen Roughness"].default_value = 0.4
    return m.m


sc.render.engine = "CYCLES"
sc.cycles.shading_system = True      # OSL


def glas_mat(name, konst, hell, achse=(1, 0, 0)):
    """Glas, Wasser, Schatten: dieselbe Rechnung wie in Unreal (Texte aus ae_wiese.py), als OSL. hell = Maßstab der Helligkeit."""
    import re
    flug = konst == "WING_HLSL"
    src = open(os.path.join(ROH, "..", "Content", "Python", "ae_materialien_ameisen.py" if flug else "ae_wiese.py"), encoding="utf-8").read()
    code = re.search(konst + r' = r"""(.*?)"""', src, re.S).group(1)
    code = re.sub(r"\breturn (.*?);", r"vector Base = \1;", code).replace("float3(", "vector(").replace("float3 ", "vector ").replace("saturate(", "sat(").replace("lerp(", "mix(").replace("fwidth(", "filterwidth(")
    if konst == "SCHATTEN_HLSL":
        kopf = "float Q = UVW[0]; float L = UVW[1];"
    elif flug:
        kopf = "vector U = UVW; float X = 0; float Rau = 0; float Spec = 0;"
    else:                            # Blender (x rechts, y hinten, z oben) -> Unreal (X hinten, Y rechts, Z oben)
        kopf = "normal Nb = N; vector V = vector(I[1], I[0], I[2]); vector Nu = vector(Nb[1], Nb[0], Nb[2]); vector A = vector(Achse[1], Achse[0], Achse[2]);"
        code = re.sub(r"\bN\b", "Nu", code)
    osl = """float sat(float x) { return clamp(x, 0.0, 1.0); }
shader %s(vector UVW = 0, float Glanz = 1.0, float Hell = 1.0, float Licht = 1.0, vector Achse = 0, float VR = 0, float D0 = 0, float D1 = 0, output closure color C = 0) {
float Opac = 0; vector Glow = 0;
%s
%s
C = color(Glow[0], Glow[1], Glow[2]) * Hell * emission() + color(Base[0], Base[1], Base[2]) * %s + (1.0 - Opac) * transparent();
%s
}""" % (name, kopf, code, "Opac * (diffuse(N) + 0.5 * translucent(N))" if flug else "Licht * Hell * emission()",
             "C += 0.08 * Spec * Opac * microfacet(\"ggx\", N, 0.4, 1.5, 0);" if flug else "")
    # bpy aus pip bringt oslquery nicht mit: selbst übersetzen und die Ein- und Ausgänge von Hand anlegen
    from cycles.osl import update_internal_script
    if konst in ("GLAS_HLSL", "WASSER_HLSL"):     # in Unreal einseitig
        osl = osl[:-1] + "if (backfacing()) C = transparent();\n}"
    t = bpy.data.texts.new(name + ".osl")
    t.write(osl)
    m = Mat(name)
    s = m.n("ShaderNodeScript", mode="INTERNAL")
    s.script = t
    ok, _, code, pruef = update_internal_script(lambda art, text: print("OSL", name, art, text), t)
    if not ok:
        raise RuntimeError("OSL nicht übersetzt: " + name)
    s.bytecode, s.bytecode_hash = code, pruef
    for art, n in (("NodeSocketVector", "UVW"), ("NodeSocketFloat", "Glanz"), ("NodeSocketFloat", "Hell"), ("NodeSocketFloat", "Licht"), ("NodeSocketVector", "Achse"), ("NodeSocketFloat", "VR"), ("NodeSocketFloat", "D0"), ("NodeSocketFloat", "D1")):
        s.inputs.new(type=art, name=n, identifier=n)
    s.outputs.new(type="NodeSocketShader", name="C", identifier="C")
    s.inputs["Glanz"].default_value = 1.5 if GLAS else 1.0      # Werte wie AAntIntro::ApplyLight
    s.inputs["Licht"].default_value = 3.0 if GLAS else 2.4
    if flug:
        c = m.n("ShaderNodeSeparateColor")
        m.link(m.n("ShaderNodeVertexColor").outputs[0], c.inputs[0])
        m.link(c.outputs[0], s.inputs["VR"])
        for d in ("D0", "D1"):
            m.link(m.n("ShaderNodeAttribute", attribute_type="OBJECT", attribute_name=d.lower()).outputs["Fac"], s.inputs[d])
    s.inputs["Hell"].default_value = hell
    s.inputs["Achse"].default_value = achse
    m.link(m.n("ShaderNodeUVMap").outputs[0], s.inputs["UVW"])
    m.link(s.outputs[0], next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
    return m.m


AMEISE = {0: panzer(), 1: simple("brut", (0.86, 0.80, 0.66), 0.4, Subsurface_Weight=0.5, Subsurface_Radius=(0.05, 0.04, 0.03)),
          2: simple("honig", (0.95, 0.55, 0.12), 0.03, Transmission_Weight=0.9, IOR=1.48), 3: simple("korn", (0.10, 0.065, 0.04), 0.9), 4: glas_mat("fluegel", "WING_HLSL", 1.0)}


def glas_teile(base):
    hell = 0.4 if GLAS else 1.0      # weiße Fläche: Unreal 7 lx / pi = 2,2, hier 0,9 (Holztisch); Wiese etwa gleich
    achse = base.to_3x3() @ Vector((1, 0, 0))
    g = glas_mat("glas", "GLAS_HLSL", hell, achse)
    klar = [("wasser", glas_mat("wasser", "WASSER_HLSL", hell, achse)), ("blase", g), ("glas", g)]
    if GLAS:
        klar.append(("schatten", glas_mat("schatten", "SCHATTEN_HLSL", hell)))
    for n, m in klar:
        add(mesh(n, n + ".bin", m), base).visible_shadow = False      # wie in Unreal: Glas wirft keinen Schatten
    watte = simple("watte", (0.86, 0.86, 0.84), 1.0, Subsurface_Weight=0.4, Sheen_Weight=0.6)
    add(mesh("watte0", "watte0.bin", simple("nass", (0.62, 0.64, 0.62), 0.55, Subsurface_Weight=0.4)), base)
    if GLAS:
        add(mesh("watte1", "watte1.bin", watte), base)


w = bpy.data.worlds.new("w")
sc.world = w
w.use_nodes = True
wt = w.node_tree
bg = next(n for n in wt.nodes if n.type == "BACKGROUND")

if GLAS:
    bg.inputs[0].default_value = (0.35, 0.42, 0.5, 1)
    bg.inputs[1].default_value = 0.08
    glas_teile(Matrix.Translation((0, 0, 0)))
    holz = Mat("holz")
    tc = holz.n("ShaderNodeNewGeometry").outputs["Position"]
    v = holz.n("ShaderNodeVectorMath", operation="SCALE")
    holz.link(tc, v.inputs[0])
    v.inputs["Scale"].default_value = 1 / 40.0
    f = next(x for x in sorted(os.listdir(os.path.join(ROH, "Texturen"))) if x.startswith("oak_") and "_diff" in x)
    holz.link(holz.tex(os.path.join(ROH, "Texturen", f), False, v.outputs[0]), holz.b.inputs["Base Color"])
    holz.b.inputs["Roughness"].default_value = 0.45
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -0.86))
    bpy.context.object.data.materials.append(holz.m)
    lamp = bpy.data.lights.new("lampe", "SPOT")
    lamp.energy, lamp.spot_size, lamp.shadow_soft_size, lamp.color = 60000, 0.9, 3.0, (1.0, 0.86, 0.68)
    lo = bpy.data.objects.new("lampe", lamp)
    lo.location = (-14, -18, 32)
    lo.rotation_euler = (Vector((7, 0, 0)) - lo.location).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(lo)
else:
    # Himmel: gleiche Drehung wie Film::DomeMesh
    env = wt.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(os.path.join(HERE, "..", "Deko", "quellen", "meadow_2.hdr"))
    mp, tc = wt.nodes.new("ShaderNodeMapping"), wt.nodes.new("ShaderNodeTexCoord")
    turn = 2 * math.pi * (0.6003 - 0.5) - 0.62
    mp.inputs["Rotation"].default_value = (0, 0, -math.pi / 2 - turn)
    wt.links.new(tc.outputs["Generated"], mp.inputs[0])
    wt.links.new(mp.outputs[0], env.inputs[0])
    lim = wt.nodes.new("ShaderNodeMix")      # Sonne im Foto kappen: das Sonnenlicht kommt von der Lampe unten
    lim.data_type, lim.blend_type = "RGBA", "DARKEN"
    lim.inputs[0].default_value = 1.0
    lim.inputs[7].default_value = (12, 12, 12, 1)
    wt.links.new(env.outputs[0], lim.inputs[6])
    wt.links.new(lim.outputs[2], bg.inputs[0])
    bg.inputs[1].default_value = 3.2
    sun = bpy.data.lights.new("sonne", "SUN")
    sun.energy, sun.angle, sun.color = 16.0, 0.02, (1.0, 0.90, 0.74)
    so = bpy.data.objects.new("sonne", sun)
    so.rotation_euler = B(S["sun"]).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(so)

    erde = stein("erde", "T_Erde", 3.2, (0.115, 0.076, 0.048), 0.92)
    add(mesh("fein", "boden_fein.bin", erde))
    add(mesh("grob", "boden_grob.bin", erde))
    halm = simple("halm", (0.16, 0.24, 0.05), 0.5, Subsurface_Weight=0.25)
    add(mesh("halm", "halm.bin", halm))
    A = B(S["tube"][3:6]).normalized()
    side = Vector((0, 0, 1)).cross(A).normalized()
    base = Matrix.Translation(B(S["tube"][:3])) @ Matrix((A, side, A.cross(side))).transposed().to_4x4()
    glas_teile(base)

    info = json.load(open(os.path.join(ROH, "Wiese", "wiese.json")))
    info.update(json.load(open(os.path.join(ROH, "Deko", "deko.json"))))
    MATS = {}

    def mat_for(key):
        if key in MATS:
            return MATS[key]
        wiese = key in ("gras", "loewenzahn", "kraut")
        if key in ("steine", "felsen", "krume"):
            spec = {"steine": ("T_Stein_hell", 3.4, (0.30, 0.25, 0.19), 0.6), "felsen": ("T_Stein_grau", 3.4, (0.25, 0.24, 0.22), 0.6), "krume": ("T_Erde", 1.6, (0.10, 0.066, 0.042), 0.92)}[key]
            r = stein(key, *spec)
        else:
            r = pbr(key, "Wiese" if wiese else "Deko", key, key not in ("rinde", "zweig"), {"moos": (0.8, 1.0, 0.45), "zweig": (0.75, 0.65, 0.55), "laub": (0.85, 0.75, 0.68)}.get(key, (1, 1, 1)), key == "moos")
        MATS[key] = r
        return r

    fix = Matrix(((0, -1, 0, 0), (1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))) @ Matrix.Scale(100, 4)   # Umkehr von backen.save
    forms = []
    for name in S["meshes"]:
        folder = "Wiese" if os.path.exists(os.path.join(ROH, "Wiese", name + ".glb")) else "Deko"
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(ROH, folder, name + ".glb"))
        o = next(x for x in bpy.data.objects if x not in before and x.type == "MESH")
        me = o.data
        me.transform(fix @ o.matrix_world)
        me.materials.clear()
        me.materials.append(mat_for(info[name]["textur"]))
        for x in [x for x in bpy.data.objects if x not in before]:
            bpy.data.objects.remove(x)
        forms.append(me)
    kams = []
    if FAEDEN:
        for p_ in BILDER[::5] + BILDER[-1:]:
            F = json.load(open(p_))
            a_, b_ = np.array(F["cam"][:3]), np.array(F["cam"][3:])
            d_ = (b_ - a_) / np.linalg.norm(b_ - a_)
            kams.append((a_, d_, a_ + d_ * F["focus"], math.radians(F["fov"]) * 0.5 * 1.2))

    def sichtbar(q):
        p, r = np.array(q[1:4]), 9.0 if json_gross(q) else 1.5
        for a_, d_, z_, w_ in kams:
            v = p - a_
            l = np.linalg.norm(v)
            if np.linalg.norm(p - z_) < 5 + 2 * r or l < 2 * r or math.acos(max(-1, min(1, v @ d_ / l))) < w_ + math.atan2(r, l):
                return True
        return not kams

    def json_gross(q):
        return forms[q[0]]["groesse"] * q[8] > 1.5

    for me in forms:
        co_ = np.empty(len(me.vertices) * 3, np.float32)
        me.vertices.foreach_get("co", co_)
        me["groesse"] = float(np.abs(co_).max())
    for q in S["inst"]:
        if not sichtbar(q):
            continue
        up = Vector((q[4], q[6], q[5])).normalized()
        rot = Vector((0, 0, 1)).rotation_difference(up).to_matrix().to_4x4() @ Matrix.Rotation(q[7], 4, "Z")
        add(forms[q[0]], Matrix.Translation(B(q[1:4])) @ rot @ Matrix.Scale(q[8], 4))

teile, vorrat = {}, {}
if FAEDEN:
    sc.render.threads_mode, sc.render.threads = "FIXED", FAEDEN
cam = bpy.data.cameras.new("cam")
co = bpy.data.objects.new("cam", cam)
sc.collection.objects.link(co)
sc.camera = co
cam.clip_start, cam.clip_end, cam.sensor_width = 0.05, 10000, 36
sc.render.engine = "CYCLES"
sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.max_bounces = PROBEN, True, 8
sc.cycles.transparent_max_bounces = 250
sc.render.resolution_x, sc.render.resolution_y = BREITE, BREITE * 9 // 16
sc.view_settings.view_transform = "AgX"
sc.view_settings.look = "AgX - Medium High Contrast"
sc.render.use_persistent_data = True
sc.render.image_settings.file_format = "JPEG"
sc.render.image_settings.quality = 92
for path in BILDER[TEIL::TEILE]:
    F = json.load(open(path))
    ziel_jpg = os.path.join(os.path.abspath(ZIEL), os.path.splitext(os.path.basename(path))[0] + ".jpg")
    if FAEDEN and (os.path.exists(ziel_jpg) or F["black"] > 0.985):
        continue
    objs = []
    benutzt = {}
    for q in F["ants"]:
        k = q[0]
        if k not in teile:
            teile[k] = mesh("teil%d" % k, "teil_%d.bin" % k, AMEISE[S["groups"][k]])
        fwd, up = B(q[4:7]).normalized(), B(q[7:10]).normalized()
        sd = -up.cross(fwd).normalized() if up.cross(fwd).length > 1e-6 else Vector((1, 0, 0))      # Händigkeit gespiegelt
        up = -fwd.cross(sd).normalized()
        # Mesh-Achsen (x Seite, y oben, z vorne) liegen im Blender-Mesh als (x, z, y)
        m = Matrix((sd * q[10], fwd * q[12], up * q[11])).transposed().to_4x4()
        m.translation = B(q[1:4])
        n_ = benutzt[k] = benutzt.get(k, 0) + 1     # Objekte wiederverwenden: Anlegen und Löschen ist teuer
        lager = vorrat.setdefault(k, [])
        if len(lager) < n_:
            lager.append(add(teile[k], m))
        o = lager[n_ - 1]
        o.matrix_world = m
        o.hide_render = False
        o["d0"], o["d1"] = float(q[13]), float(q[14])
        o.update_tag()
    for k, lager in vorrat.items():
        for o in lager[benutzt.get(k, 0):]:
            o.hide_render = True
    c = F["cam"]
    if F.get("fill", 0) > 0:         # Aufheller neben der Kamera wie AAntIntro::TickFilm (weiße Fläche: lx / pi)
        P_, Z_ = B(c[:3]), B(c[3:])
        d = (Z_ - P_).normalized()
        ziel = P_ + d * F["focus"]
        li = bpy.data.lights.new("aufheller", "POINT")
        lo = bpy.data.objects.new("aufheller", li)
        lo.location = P_ - d * 2 + d.cross(Vector((0, 0, 1))).normalized() * 3 + Vector((0, 0, 2.5))
        li.shadow_soft_size = 1.5
        li.energy = 1.6 * F["fill"] / math.pi * 4 * math.pi ** 2 * (lo.location - ziel).length_squared   # Sonne hier 16 statt 9 lx
        sc.collection.objects.link(lo)
        objs.append(lo)
    co.location = B(c[:3])
    co.rotation_euler = (B(c[3:]) - B(c[:3])).to_track_quat("-Z", "Y").to_euler()
    cam.angle = math.radians(F["fov"])
    cam.dof.use_dof = F["blur"] > 0
    cam.dof.focus_distance = F["focus"]
    # Zerstreuungskreis: blur 1 = Öffnung mit 0,3 cm Durchmesser (Brennweite rechnet Blender in mm, Szene in cm)
    cam.dof.aperture_fstop = cam.lens * 0.001 / (2 * 0.15 * max(F["blur"], 0.01)) 
    sc.render.filepath = ziel_jpg
    bpy.ops.render.render(write_still=True)
    print("Bild", sc.render.filepath, len(F["ants"]), flush=True)
    for o in objs:
        bpy.data.objects.remove(o)
