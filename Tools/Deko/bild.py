# -*- coding: utf-8 -*-
"""Bilder des Terrariums ohne Unreal (Blender Cycles): python3 bild.py AUSGABE [Ansicht ...] [--breite 1200] [--proben 48]
Vorher: backen.py (Formen, Texturen), build/dekoszene out [Stunden]. Licht und Zimmer wie in ae_aufbau.py."""
import json
import math
import os
import re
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


LICHT = opt("--licht", "spiel")         # "spiel" = wie ae_aufbau.py, "vorher" = VERSION 67 bis 70
BREITE, PROBEN, SZENE = opt("--breite", 1200), opt("--proben", 48), opt("--szene", os.path.join(HERE, "out"))
FILM, AB, HELL = opt("--film", 0), opt("--ab", 0), opt("--hell", 0.0)      # Bilder einer Schleife mit Luftzug; Belichtung in Blenden
EXTRA = opt("--extra", "")               # Python-Dateien (mit Komma), die nach der Deko in dieser Szene laufen, etwa biotop.py
OUT, WANT = os.path.abspath(args[0]), args[1:] or ["vorne", "schraeg", "oben", "nah"]

bpy.ops.wm.read_factory_settings(use_empty=True)
with bpy.data.libraries.load(os.path.join(HERE, "out", "teile.blend")) as (src, dst):
    dst.meshes = [n for n in src.meshes if n.startswith("V_")]
_bio = os.path.join(HERE, "out", "biotop.blend")            # Formen aus biotop_backen.py
if os.path.exists(_bio):
    with bpy.data.libraries.load(_bio) as (src, dst):
        dst.meshes = [n for n in src.meshes if n.startswith("V_")]
sc = bpy.context.scene
S = json.load(open(os.path.join(SZENE, "szene.json")))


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

    def math(self, op, a, b=None):
        x = self.n("ShaderNodeMath", operation=op)
        for i, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                x.inputs[i].default_value = v
            else:
                self.link(v, x.inputs[i])
        return x.outputs[0]

    def mix(self, blend, fac, a, b):
        x = self.n("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        for i, v in ((0, fac), (6, a), (7, b)):
            if isinstance(v, (int, float)):
                x.inputs[i].default_value = v
            elif isinstance(v, tuple):
                x.inputs[i].default_value = (*v, 1)
            else:
                self.link(v, x.inputs[i])
        return x.outputs[2]

    def tex(self, path, data, vec=None, box=False):
        x = self.n("ShaderNodeTexImage", image=img(path, data))
        if box:
            x.projection, x.projection_blend = "BOX", 0.3
        if vec is not None:
            self.link(vec, x.inputs[0])
        return x


def tri(m, name, tile, off=(0, 0, 0), maske=True):
    """Kachelbares Foto dreiseitig projiziert, wie STEIN_HLSL in ae_deko.py. Gibt (Farbe relativ, Maske, Normale)."""
    geo = m.n("ShaderNodeNewGeometry").outputs["Position"]
    v = m.n("ShaderNodeVectorMath", operation="MULTIPLY_ADD")
    m.link(geo, v.inputs[0])
    v.inputs[1].default_value = (1 / tile,) * 3
    v.inputs[2].default_value = off
    p = os.path.join(ROH, "Deko", name + "_")
    return (m.tex(p + "farbe.jpg", False, v.outputs[0], True).outputs[0], m.tex(p + "maske.jpg", True, v.outputs[0], True).outputs[0] if maske else None)


def stueckzahl(m):
    """Zufallszahl des Stücks (Inst.tint) aus der Objektfarbe, wie PerInstanceRandom im Spiel."""
    x = m.n("ShaderNodeSeparateColor")
    m.link(m.n("ShaderNodeObjectInfo").outputs["Color"], x.inputs[0])
    return x.outputs[0]


def stein_mat(key, fest=False):
    m = Mat("D_" + key)
    tint = stueckzahl(m)        # Einzelstücke (fest=True) wie im Spiel: mittlere Farbe
    ramp = m.n("ShaderNodeValToRGB")
    if fest:
        ramp.inputs[0].default_value = 0.5
    else:
        m.link(tint, ramp.inputs[0])
    cs = {"steine": ((0.085, 0.070, 0.053), (0.140, 0.121, 0.095), (0.205, 0.186, 0.155)),
          "felsen": ((0.13, 0.13, 0.13), (0.27, 0.26, 0.24), (0.46, 0.44, 0.40)),
          "bachfels": ((0.088, 0.080, 0.067), (0.125, 0.114, 0.095), (0.175, 0.160, 0.133)),
          "krume": ((0.045, 0.033, 0.022), (0.061, 0.044, 0.028), (0.080, 0.057, 0.035))}[key]
    ramp.color_ramp.elements.new(0.5)
    for e, c in zip(ramp.color_ramp.elements, cs):
        e.color = (*c, 1)
    t = {"steine": "T_Stein_hell", "felsen": "T_Stein_grau", "bachfels": "T_Stein_grau", "krume": "T_Erde"}[key]
    tile = 1.6 if key == "krume" else 3.4
    big, mask = tri(m, t, tile)
    fine, _ = tri(m, t, tile / 4.3, (0.31, 0.77, 0.13))
    if key == "krume":          # wie KOERNCHEN_HLSL im Spiel: Körnchen statt des hier längst weichen Fotos
        ko = m.n("ShaderNodeTexVoronoi")
        m.link(m.n("ShaderNodeNewGeometry").outputs["Position"], ko.inputs["Vector"])
        ko.inputs["Scale"].default_value = 85.0
        gr_ = m.n("ShaderNodeRGBToBW")
        m.link(ko.outputs["Color"], gr_.inputs[0])
        fine = m.mix("MIX", gr_.outputs[0], (0.17, 0.17, 0.17), (0.56, 0.54, 0.50))
    grund = ramp.outputs[0]
    if key == "krume" and not fest:
        oi, sb, sc_ = m.n("ShaderNodeObjectInfo"), m.n("ShaderNodeAttribute", attribute_name="Sauber"), m.n("ShaderNodeSeparateColor")
        m.link(sb.outputs[0], sc_.inputs[0])
        sk_ = m.n("ShaderNodeVectorMath"); sk_.operation = "SCALE"
        m.link(oi.outputs["Color"], sk_.inputs[0]); m.link(m.math("ADD", m.math("MULTIPLY", sc_.outputs[2], 0.50), 0.42), sk_.inputs["Scale"])
        grund = m.mix("MIX", oi.outputs["Alpha"], sk_.outputs[0], grund)
    col = m.mix("MULTIPLY", 1.0, grund, big)
    col = m.mix("MULTIPLY", 0.6, col, m.mix("MULTIPLY", 1.0, fine, (2.857, 2.857, 2.857)))
    col = m.mix("MULTIPLY", 1.0, col, (2.857, 2.857, 2.857))
    vc = m.n("ShaderNodeAttribute", attribute_name="Sauber")
    sp = m.n("ShaderNodeSeparateColor")
    m.link(vc.outputs[0], sp.inputs[0])
    col = m.mix("MIX", sp.outputs[0], m.mix("MULTIPLY", 1.0, fine, (0.2, 0.126, 0.077)), col)
    col = m.mix("MULTIPLY", 1.0, col, m.math("ADD", m.math("MULTIPLY", sp.outputs[1], 0.58), 0.42))      # nasser Rand der Schalen
    m.link(col, m.b.inputs["Base Color"])
    m.link(m.math("ADD", m.math("MULTIPLY", sp.outputs[1], 0.64), 0.16), m.b.inputs["Roughness"])
    m.b.inputs["Specular IOR Level"].default_value = 0.35
    bw = m.n("ShaderNodeRGBToBW")
    m.link(m.mix("MIX", 0.5, big, fine), bw.inputs[0])
    bump = m.n("ShaderNodeBump")
    bump.inputs[0].default_value = 0.7
    bump.inputs[1].default_value = 0.05
    m.link(bw.outputs[0], bump.inputs["Height"])
    m.link(bump.outputs[0], m.b.inputs["Normal"])
    return m.m


def natur(m, key, col, tint):
    """Wie FARBE_HLSL in ae_deko.py, mit denselben Zahlen (TINT)."""
    quelle = open(os.path.join(ROH, "..", "Content", "Python", "ae_deko.py"), encoding="utf-8").read()
    dunkel, hell, satt, welk = (PFLANZE[key][0] if key in PFLANZE else eval(re.search(r"^TINT = (\{.*?^\})", quelle, re.S | re.M).group(1))[key])
    pos = m.n("ShaderNodeNewGeometry").outputs["Position"]

    def wolke(groesse):
        x = m.n("ShaderNodeTexNoise")
        m.link(pos, x.inputs[0])
        x.inputs[2].default_value, x.inputs[3].default_value = groesse, 1.5
        return x.outputs[0]

    def bereich(x, a, b):
        r = m.n("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
        m.link(x, r.inputs[0])
        r.inputs[1].default_value, r.inputs[2].default_value = a, b
        return r.outputs[0]
    bw = m.n("ShaderNodeRGBToBW")
    m.link(col, bw.inputs[0])
    wo = m.math("ADD", m.math("MULTIPLY", tint, 0.5), m.math("MULTIPLY", m.math("SUBTRACT", wolke(0.45), 0.5), 2.2))
    cl = m.n("ShaderNodeClamp")
    m.link(m.math("ADD", wo, 0.25), cl.inputs[0])
    c = m.mix("MULTIPLY", 1.0, m.mix("MIX", satt, bw.outputs[0], col), m.mix("MIX", cl.outputs[0], dunkel, hell))
    fleck = bereich(m.math("ADD", m.math("MULTIPLY", wolke(2.1), 0.7), m.math("MULTIPLY", tint, 0.3)), 0.56, 0.78)
    return m.mix("MIX", m.math("MULTIPLY", fleck, welk), c, m.mix("MULTIPLY", 1.0, bw.outputs[0], (1.12, 0.88, 0.56)))


def aus_deko(name, muster):
    q = open(os.path.join(ROH, "..", "Content", "Python", "ae_deko.py"), encoding="utf-8").read()
    return eval(re.search(r"^%s = (\{%s\})" % (name, muster), q, re.S | re.M).group(1))


PFLANZE, FELS = aus_deko("PFLANZE", ".*?^"), aus_deko("FELS", ".*?")
LAUBNETZ = aus_deko("LAUBNETZ", ".*?")
SCAN = aus_deko("SCAN", ".*?")
FELS_NAH = 0.85 if "nah" in " ".join(sys.argv) else 0.0
HOLZ = {"kiefer": "borke", "tanne": "tannenholz"}


def scan_mat(key):
    """Wie SCAN_HLSL in ae_deko.py."""
    ton, satt, moos = SCAN[key]
    m = Mat("D_" + key)
    p = os.path.join(ROH, "Deko", "T_Deko_%s_" % key)
    foto = m.tex(p + "farbe.jpg", False).outputs[0]
    mask, ecke, nor = m.n("ShaderNodeSeparateColor"), m.n("ShaderNodeSeparateColor"), m.n("ShaderNodeSeparateXYZ")
    m.link(m.tex(p + "maske.jpg", True).outputs[0], mask.inputs[0])
    m.link(m.n("ShaderNodeVertexColor").outputs[0], ecke.inputs[0])
    ort = m.n("ShaderNodeNewGeometry")
    m.link(ort.outputs["Normal"], nor.inputs[0])
    nm = m.n("ShaderNodeNormalMap")
    m.link(m.tex(p + "normal.jpg", True).outputs[0], nm.inputs[1])
    m.link(nm.outputs[0], m.b.inputs["Normal"])

    def rausch(k, lagen):
        x = m.n("ShaderNodeTexNoise")
        m.link(ort.outputs["Position"], x.inputs[0])
        x.inputs[2].default_value, x.inputs[3].default_value = k, lagen
        return x.outputs[0]

    def stufe(x, a, b):
        y = m.n("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
        m.link(x, y.inputs[0])
        y.inputs[1].default_value, y.inputs[2].default_value = a, b
        return y.outputs[0]
    bw = m.n("ShaderNodeRGBToBW")
    m.link(foto, bw.inputs[0])
    c = m.mix("MULTIPLY", 1.0, m.mix("MIX", satt, bw.outputs[0], foto), ton)
    fein = rausch(24, 2)
    if key != "stamm":                                 # Mineralkorn und Krustenflechten
        c = m.mix("MIX", m.math("MULTIPLY", stufe(rausch(95, 0), 0.60, 0.76), 0.55), c, m.mix("MULTIPLY", 1.0, c, (1.9, 1.9, 1.9)))
        c = m.mix("MIX", m.math("MULTIPLY", stufe(rausch(80, 0), 0.60, 0.76), 0.50), c, (0.01, 0.01, 0.01))
        warp, v = m.n("ShaderNodeVectorMath", operation="ADD"), m.n("ShaderNodeTexVoronoi")
        wn = m.n("ShaderNodeTexNoise")
        m.link(ort.outputs["Position"], wn.inputs[0])
        wn.inputs[2].default_value, wn.inputs[3].default_value = 9.0, 2
        ws = m.n("ShaderNodeVectorMath", operation="SCALE")
        m.link(wn.outputs[1], ws.inputs[0])
        ws.inputs["Scale"].default_value = 0.16
        m.link(ort.outputs["Position"], warp.inputs[0])
        m.link(ws.outputs[0], warp.inputs[1])
        m.link(warp.outputs[0], v.inputs["Vector"])
        v.inputs["Scale"].default_value = 0.8
        vz = m.n("ShaderNodeSeparateColor")
        m.link(v.outputs["Color"], vz.inputs[0])
        rel = m.math("DIVIDE", v.outputs["Distance"], m.math("ADD", m.math("MULTIPLY", m.math("POWER", vz.outputs[1], 2.0), 0.30), 0.12))
        fl = m.math("MULTIPLY", m.math("LESS_THAN", rel, 1.0), m.math("GREATER_THAN", vz.outputs[0], 0.62))
        fl = m.math("MULTIPLY", m.math("MULTIPLY", fl, stufe(rausch(13, 1), 0.30, 0.50)), m.math("MULTIPLY", ecke.outputs[1], 0.85))
        lf = m.mix("MIX", m.math("GREATER_THAN", vz.outputs[2], 0.65), (0.235, 0.240, 0.205), m.mix("MIX", m.math("GREATER_THAN", vz.outputs[2], 0.85), (0.190, 0.185, 0.110), (0.330, 0.200, 0.060)))
        hl = m.math("ADD", m.math("ADD", m.math("MULTIPLY", stufe(rel, 0.62, 0.95), 0.4), m.math("MULTIPLY", fein, 0.5)), 0.45)
        c = m.mix("MIX", fl, c, m.mix("MULTIPLY", 1.0, lf, m.mix("MIX", 1.0, hl, hl)))
    gruen = stufe(m.math("ADD", m.math("MULTIPLY", rausch(1.3, 2), 0.72), m.math("MULTIPLY", fein, 0.28)), 0.44, 0.60)
    gruen = m.math("MULTIPLY", m.math("MULTIPLY", gruen, stufe(nor.outputs[2], 0.15, 0.65)), m.math("MULTIPLY", ecke.outputs[1], moos * 0.85))
    c = m.mix("MIX", gruen, c, m.mix("MIX", fein, (0.020, 0.031, 0.008), (0.077, 0.095, 0.023)))
    ab = m.math("SUBTRACT", 1.0, ecke.outputs[1])
    f2 = m.math("MULTIPLY", m.math("ADD", fein, rausch(9, 1)), 0.5)
    erde = m.math("ADD", m.math("ADD", m.math("MULTIPLY", ab, 0.72), m.math("MULTIPLY", m.math("SUBTRACT", f2, 0.5), 0.90)), m.math("MULTIPLY", m.math("SUBTRACT", 1.0, ecke.outputs[0]), 0.35))
    erde = m.math("MULTIPLY", stufe(erde, 0.60, 0.80), 0.88)
    c = m.mix("MIX", erde, m.mix("MULTIPLY", ab, c, (0.75, 0.75, 0.75)), m.mix("MIX", fein, (0.018, 0.012, 0.007), (0.086, 0.056, 0.035)))
    tief = m.math("POWER", m.math("ADD", m.math("MULTIPLY", ecke.outputs[0], 0.85), 0.15), 1.6)
    m.link(m.mix("MULTIPLY", 1.0, c, m.mix("MIX", tief, (0.30, 0.27, 0.24), (1.1, 1.1, 1.1))), m.b.inputs["Base Color"])
    m.link(mask.outputs[1], m.b.inputs["Roughness"])
    return m.m


def laubnetz(m, key, col, nm):
    """Wie LAUBNETZ_HLSL in ae_deko.py: feines Adernetz auf trockenem Laub, nur nah."""
    uv = m.n("ShaderNodeUVMap").outputs[0]
    nah = m.math("MAXIMUM", m.math("MINIMUM", m.math("SUBTRACT", 1.5, m.math("DIVIDE", m.n("ShaderNodeCameraData").outputs[2], 5.0)), 1.0), 0.0)
    kante, zelle = (m.n("ShaderNodeTexVoronoi", voronoi_dimensions="2D", feature=f) for f in ("DISTANCE_TO_EDGE", "F1"))
    for v in (kante, zelle):
        m.link(uv, v.inputs["Vector"])
        v.inputs["Scale"].default_value = LAUBNETZ[key]
    feld = m.n("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
    m.link(kante.outputs[0], feld.inputs[0])
    feld.inputs[1].default_value, feld.inputs[2].default_value = 0.0, 0.15
    ton = m.n("ShaderNodeSeparateColor")
    m.link(zelle.outputs[1], ton.inputs[0])
    hell = m.math("ADD", m.math("MULTIPLY", ton.outputs[0], 0.32), 0.82)
    k = m.math("ADD", m.math("MULTIPLY", feld.outputs[0], m.math("SUBTRACT", hell, 1.12)), 1.12)
    k = m.math("ADD", m.math("MULTIPLY", m.math("SUBTRACT", k, 1.0), nah), 1.0)
    bump = m.n("ShaderNodeBump")
    m.link(m.math("MULTIPLY", nah, 0.16), bump.inputs[0])
    bump.inputs[1].default_value = 0.003
    m.link(feld.outputs[0], bump.inputs["Height"])
    m.link(nm.outputs[0], bump.inputs["Normal"])
    m.link(bump.outputs[0], m.b.inputs["Normal"])
    f = m.n("ShaderNodeVectorMath", operation="SCALE")
    m.link(col, f.inputs[0])
    m.link(k, f.inputs["Scale"])
    return f.outputs[0]


def biotop_mat(key):
    """Pflanzen (Licht zwischen den Blättern in der Eckenfarbe rot) und Felsen (Schatten in Spalten, Erde am Fuß) des Biotops."""
    m = Mat("D_" + key)
    p = os.path.join(ROH, "Deko", "T_Deko_%s_" % key)
    col = m.tex(p + "farbe.jpg", False).outputs[0]
    mask, ecke = m.n("ShaderNodeSeparateColor"), m.n("ShaderNodeSeparateColor")
    m.link(m.tex(p + "maske.jpg", True).outputs[0], mask.inputs[0])
    m.link(m.n("ShaderNodeVertexColor").outputs[0], ecke.inputs[0])
    nm = m.n("ShaderNodeNormalMap")
    m.link(m.tex(p + "normal.jpg", True).outputs[0], nm.inputs[1])
    m.link(nm.outputs[0], m.b.inputs["Normal"])
    if key in ("halm", "gras"):
        nm.inputs[0].default_value = 0.3
    m.link(mask.outputs[1], m.b.inputs["Roughness"])
    if key in FELS:
        nm.inputs[0].default_value = 1.0 - 0.9 * FELS_NAH
        weich = m.n("ShaderNodeTexImage")            # ganz nah nur noch die Tönung des Fotos, wie das gröbere Mip in Unreal
        weich.image = bpy.data.images.load(p + "farbe.jpg").copy()
        weich.image.scale(256, 256)
        col, blass = m.mix("MIX", FELS_NAH, col, weich.outputs[0]), m.n("ShaderNodeRGBToBW")
        m.link(col, blass.inputs[0])
        col = m.mix("MULTIPLY", 1.0, m.mix("MIX", 0.65, blass.outputs[0], col), FELS[key])
        gross, klein = (m.mix("MULTIPLY", 1.0, tri(m, "T_Stein_fels", k, o, False)[0], (2.857,) * 3) for k, o in ((2.6, (0.17, 0.53, 0.29)), (0.8, (0.31, 0.77, 0.13))))
        col = m.mix("MULTIPLY", 0.95, m.mix("MULTIPLY", 0.95, col, gross), klein)
        bw, bump = m.n("ShaderNodeRGBToBW"), m.n("ShaderNodeBump")
        m.link(m.mix("MIX", 0.35, gross, klein), bw.inputs[0])
        bump.inputs[0].default_value, bump.inputs[1].default_value = 0.9, 0.05
        m.link(bw.outputs[0], bump.inputs["Height"])
        m.link(nm.outputs[0], bump.inputs["Normal"])
        m.link(bump.outputs[0], m.b.inputs["Normal"])
        tief = m.math("POWER", m.math("ADD", m.math("MULTIPLY", ecke.outputs[0], 0.8), 0.2), 1.5)
        col = m.mix("MULTIPLY", 1.0, col, m.mix("MIX", tief, (0.34, 0.29, 0.25), (1.1, 1.1, 1.1)))
        col = m.mix("MIX", ecke.outputs[1], (0.06, 0.038, 0.024), col)
        if key == "wand":                            # nass neben dem Wasserfall (Eckenfarbe blau)
            col = m.mix("MULTIPLY", 1.0, col, m.mix("MIX", ecke.outputs[2], (0.36, 0.38, 0.33), (1.0, 1.0, 1.0)))
            m.link(m.math("ADD", m.math("MULTIPLY", ecke.outputs[2], 0.50), 0.25), m.b.inputs["Roughness"])
    else:
        col = natur(m, key, col, stueckzahl(m))
        col = m.mix("MULTIPLY", 1.0, col, m.mix("MIX", ecke.outputs[0], (0.25, 0.25, 0.25), (1.0, 1.0, 1.0)))
        if key in LAUBNETZ:
            col = laubnetz(m, key, col, nm)
        if key in ("wedel", "kraut"):
            m.b.inputs["Specular IOR Level"].default_value = 0.2
            m.link(m.math("ADD", m.math("MULTIPLY", mask.outputs[1], 0.45), 0.50), m.b.inputs["Roughness"])
        if key in ("halm", "gras"):                      # wie ADERN_HLSL
            q = m.math("SUBTRACT", m.math("MULTIPLY", m.n("ShaderNodeVertexColor").outputs[1], 2.0), 1.0)
            wel = lambda f, a, g, v, c: m.math("MULTIPLY", m.math("COSINE", m.math("ADD", m.math("MULTIPLY", q, f), m.math("MULTIPLY", m.math(
                "SINE", m.math("ADD", m.math("MULTIPLY", q, g), v), 0.0), a)), 0.0), c)
            k = m.math("ADD", m.math("ADD", wel(47.0, 1.9, 5.3, 0.8, 0.108), wel(83.0, 2.3, 3.1, 0.0, 0.072)), 0.92)
            rippe = m.math("LESS_THAN", m.math("ABSOLUTE", q, 0.0), 0.07)
            col = m.mix("MULTIPLY", 1.0, col, m.mix("MIX", rippe, m.mix("MIX", k, (0, 0, 0), (1, 1, 1)), (1.35, 1.25, 1.2)))
            # Alter: braune Spitze, gelber Rand
            lae, pos = m.math("POWER", ecke.outputs[1], 0.5), m.n("ShaderNodeNewGeometry").outputs["Position"]
            al = m.n("ShaderNodeTexNoise")
            m.link(pos, al.inputs[0])
            al.inputs["Scale"].default_value, al.inputs["Detail"].default_value = 1.1, 0
            gr_ = m.n("ShaderNodeRGBToBW")
            m.link(col, gr_.inputs[0])

            def stufe(x, a, b):
                s_ = m.n("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
                m.link(x, s_.inputs[0])
                s_.inputs[1].default_value, s_.inputs[2].default_value = a, b
                return s_.outputs[0]
            aq = m.math("ABSOLUTE", q, 0.0)
            gelb = m.math("MULTIPLY", m.math("MULTIPLY", stufe(m.math("ADD", aq, m.math("MULTIPLY", lae, 0.35)), 0.35, 1.0), stufe(al.outputs[0], 0.48, 0.80)), 0.55)
            col = m.mix("MIX", gelb, col, m.mix("MULTIPLY", 1.0, gr_.outputs[0], (1.36, 1.06, 0.38)))
            braun = m.math("MULTIPLY", stufe(m.math("ADD", lae, m.math("MULTIPLY", m.math("POWER", al.outputs[0], 2.0), 0.36)), 0.98, 1.08), 0.9)
            col = m.mix("MIX", braun, col, m.mix("MULTIPLY", 1.0, gr_.outputs[0], (1.18, 0.80, 0.44)))
            m.b.inputs["Specular IOR Level"].default_value = 0.2
            m.link(m.math("ADD", m.math("MULTIPLY", mask.outputs[1], 0.45), 0.50), m.b.inputs["Roughness"])
    m.link(col, m.b.inputs["Base Color"])
    if key in PFLANZE and PFLANZE[key][1] > 0:
        tr, mx = m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader")
        m.link(m.mix("MULTIPLY", 1.0, col, (1.25, 1.35, 0.55)), tr.inputs[0])
        mx.inputs[0].default_value = 0.35 * PFLANZE[key][1]
        m.link(m.b.outputs[0], mx.inputs[1])
        m.link(tr.outputs[0], mx.inputs[2])
        m.link(mx.outputs[0], next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
    return m.m


def deko_mat(key):
    if key in SCAN:
        return scan_mat(key)
    if key in PFLANZE or key in FELS:
        return biotop_mat(key)
    if key in ("krume", "steine", "felsen", "bachfels"):
        return stein_mat(key)
    m = Mat("D_" + key)
    p = os.path.join(ROH, "Deko", "T_Deko_%s_" % key)
    col = m.tex(p + "farbe.jpg", False).outputs[0]
    mask = m.n("ShaderNodeSeparateColor")
    m.link(m.tex(p + "maske.jpg", True).outputs[0], mask.inputs[0])
    nm = m.n("ShaderNodeNormalMap")
    m.link(m.tex(p + "normal.jpg", True).outputs[0], nm.inputs[1])
    tint = stueckzahl(m)
    leaf = key in ("moos", "calathea", "farn", "klee", "blattpflanze", "trieb", "laub")
    col = natur(m, key, col, tint)
    if key == "moos":
        h = m.n("ShaderNodeTexCoord").outputs["Object"]
        sx = m.n("ShaderNodeSeparateXYZ")
        m.link(h, sx.inputs[0])
        dark = m.n("ShaderNodeMapRange")
        m.link(sx.outputs[2], dark.inputs[0])
        for i, v in ((1, -0.05), (2, 0.4), (3, 0.35), (4, 1.0)):
            dark.inputs[i].default_value = v
        col = m.mix("MULTIPLY", 1.0, col, dark.outputs[0])
    m.link(nm.outputs[0], m.b.inputs["Normal"])
    if key in LAUBNETZ:
        col = laubnetz(m, key, col, nm)
    m.link(col, m.b.inputs["Base Color"])
    m.link(mask.outputs[1], m.b.inputs["Roughness"])
    if leaf:
        m.b.inputs["Alpha"].default_value = 1
        m.link(m.math("GREATER_THAN", mask.outputs[2], 0.4), m.b.inputs["Alpha"])
        tr = m.n("ShaderNodeBsdfTranslucent")
        m.link(m.mix("MULTIPLY", 1.0, col, (1.1, 1.3, 0.5)), tr.inputs[0])
        mx = m.n("ShaderNodeMixShader")
        mx.inputs[0].default_value = 0.25
        out = next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL")
        tp = m.n("ShaderNodeBsdfTransparent")
        mx2 = m.n("ShaderNodeMixShader")
        m.link(m.b.outputs[0], mx.inputs[1])
        m.link(tr.outputs[0], mx.inputs[2])
        m.link(m.math("GREATER_THAN", mask.outputs[2], 0.4), mx2.inputs[0])
        m.link(tp.outputs[0], mx2.inputs[1])
        m.link(mx.outputs[0], mx2.inputs[2])
        m.link(mx2.outputs[0], out.inputs[0])
    return m.m


def soil_mat(name, crumb=False):
    m = Mat(name)
    geo = m.n("ShaderNodeNewGeometry").outputs["Position"]

    def scaled(s):
        v = m.n("ShaderNodeVectorMath", operation="SCALE")
        m.link(geo, v.inputs[0])
        v.inputs[3].default_value = s
        return v.outputs[0]
    T = os.path.join(ROH, "Texturen")
    det = m.tex(os.path.join(T, "SandDetail_Albedo.jpg"), False, scaled(1 / 5.0), True).outputs[0]
    det2 = m.tex(os.path.join(T, "ErdeFein_Albedo.jpg"), False, scaled(1 / 1.144), True).outputs[0]
    bw = m.n("ShaderNodeRGBToBW")
    m.link(det, bw.inputs[0])
    lum = m.math("DIVIDE", bw.outputs[0], 0.25)
    bw2 = m.n("ShaderNodeRGBToBW")
    m.link(det2, bw2.inputs[0])
    lum = m.math("MULTIPLY", m.math("POWER", lum, 1.25), m.math("ADD", m.math("MULTIPLY", bw2.outputs[0], 2.6), 0.35))
    # große Flecken: hellere, sandige und dunklere, humose Stellen
    nz = m.n("ShaderNodeTexNoise")
    m.link(scaled(0.35), nz.inputs[0])
    nz.inputs[3].default_value = 5
    ramp = m.n("ShaderNodeMapRange")
    m.link(nz.outputs[0], ramp.inputs[0])
    ramp.inputs[1].default_value, ramp.inputs[2].default_value = 0.35, 0.65
    deep = m.mix("MIX", ramp.outputs[0], (0.108, 0.072, 0.046), (0.152, 0.106, 0.070))
    top = m.mix("MIX", ramp.outputs[0], (0.044, 0.030, 0.020), (0.084, 0.058, 0.039))
    sx = m.n("ShaderNodeSeparateXYZ")
    m.link(geo, sx.inputs[0])
    hum = m.n("ShaderNodeMapRange")          # Humus oben, nach unten Lehm
    m.link(m.math("ADD", sx.outputs[2], m.math("MULTIPLY", nz.outputs[0], 1.6)), hum.inputs[0])
    hum.inputs[1].default_value, hum.inputs[2].default_value = S.get("erde", 12.0) - 2.4, S.get("erde", 12.0) - 0.9
    if not crumb:                        # Wurzelfilz oben an der Schnittfläche
        filz = m.n("ShaderNodeMapRange")
        m.link(m.math("ADD", sx.outputs[2], m.math("MULTIPLY", nz.outputs[0], 1.8)), filz.inputs[0])
        filz.inputs[1].default_value, filz.inputs[2].default_value = S.get("erde", 12.0) - 1.3, S.get("erde", 12.0) + 0.1
        top = m.mix("MULTIPLY", filz.outputs[0], top, (0.62, 0.62, 0.62))
    col = m.mix("MIX", hum.outputs[0], deep, top) if not crumb else top
    col = m.mix("MULTIPLY", 1.0, col, lum)
    if not crumb:
        wet = m.n("ShaderNodeAttribute", attribute_name="wet")
        w = m.n("ShaderNodeSeparateXYZ")
        m.link(wet.outputs[1], w.inputs[0])
        d = m.n("ShaderNodeMapRange")
        m.link(w.outputs[0], d.inputs[0])
        for i, v in ((1, 0.1), (2, 0.9), (3, 1.25), (4, 0.6)):
            d.inputs[i].default_value = v
        col = m.mix("MULTIPLY", 1.0, col, d.outputs[0])
    if not crumb:                        # an der Scheibe wie SAND_HLSL: Schollen und Luftspalte
        no = m.n("ShaderNodeSeparateXYZ")
        m.link(m.n("ShaderNodeNewGeometry").outputs["True Normal"], no.inputs[0])
        rand = m.math("GREATER_THAN", m.math("ABSOLUTE", sx.outputs[1]), S["size"][2] / 2 - 0.02)
        gl = m.math("MULTIPLY", rand, m.math("GREATER_THAN", m.math("ABSOLUTE", no.outputs[1]), 0.97))
        st = m.n("ShaderNodeTexNoise")
        ma = m.n("ShaderNodeVectorMath", operation="MULTIPLY")
        m.link(geo, ma.inputs[0])
        ma.inputs[1].default_value = (0.9, 0.9, 1.4)
        m.link(ma.outputs[0], st.inputs[0])
        st.inputs["Scale"].default_value, st.inputs["Detail"].default_value = 1, 5
        lu = m.n("ShaderNodeMapRange")
        m.link(st.outputs[0], lu.inputs[0])
        for i, v in ((1, 0.57), (2, 0.72), (3, 1.0), (4, 0.5)):
            lu.inputs[i].default_value = v
        fl = m.math("MULTIPLY", m.math("ADD", m.math("MULTIPLY", st.outputs[0], 1.5), 0.25), lu.outputs[0])
        col = m.mix("MIX", gl, col, m.mix("MULTIPLY", 1.0, col, fl))
    m.link(col, m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = 0.92
    m.b.inputs["Specular IOR Level"].default_value = 0.3
    bump = m.n("ShaderNodeBump")
    bump.inputs[0].default_value = 0.8
    bump.inputs[1].default_value = 0.05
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


def add(me, mw, mat, ton=0.5):
    o = bpy.data.objects.new(me.name, me)
    o.color = (ton, ton, ton, 1)
    if ton >= 3.5:                                         # Farbe des Fotos wie im Spiel (Erdwand.cpp, Ton)
        t_ = int(ton) - 4
        o.color = tuple(((t_ >> k_) % 128 / 127) ** 2 for k_ in (0, 7, 14)) + (0,)
    o.matrix_world = mw
    sc.collection.objects.link(o)
    if mat:
        if not me.materials:
            me.materials.append(mat)
        else:
            me.materials[0] = mat
    return o


# ---- Boden
P = np.fromfile(os.path.join(SZENE, "sand_p.bin"), np.float32).reshape(-1, 3)
N = np.fromfile(os.path.join(SZENE, "sand_n.bin"), np.float32).reshape(-1, 3)
W = np.fromfile(os.path.join(SZENE, "sand_w.bin"), np.float32).reshape(-1, 2)
T = np.fromfile(os.path.join(SZENE, "sand_i.bin"), np.int32).reshape(-1, 3)[:, ::-1]     # Achsentausch spiegelt: Umlaufsinn drehen
me = bpy.data.meshes.new("sand")
me.vertices.add(len(P))
me.vertices.foreach_set("co", P[:, [0, 2, 1]].ravel())
me.loops.add(len(T) * 3)
me.loops.foreach_set("vertex_index", np.ascontiguousarray(T).ravel())
me.polygons.add(len(T))
me.polygons.foreach_set("loop_start", np.arange(len(T)) * 3)
me.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
a = me.attributes.new("wet", "FLOAT_VECTOR", "POINT")
a.data.foreach_set("vector", np.c_[W, np.zeros(len(W))].astype(np.float32).ravel())
me.update()
me.normals_split_custom_set_from_vertices(N[:, [0, 2, 1]].tolist())
add(me, Matrix(), soil_mat("boden"))

# ---- Deko
mats = {}
LEAF = ("moos", "polster", "calathea", "farn", "klee", "blattpflanze", "trieb", "laub", *PFLANZE)


def korn_mat():
    """Wie KORN_HLSL in ae_deko.py: Sorte aus U, Helligkeit aus V."""
    m = Mat("korn")
    uv = m.n("ShaderNodeSeparateXYZ")
    m.link(m.n("ShaderNodeUVMap").outputs[0], uv.inputs[0])
    farbe, rau = m.n("ShaderNodeValToRGB"), m.n("ShaderNodeValToRGB")
    cs = ((0.155, 0.129, 0.094), (0.111, 0.077, 0.041), (0.089, 0.079, 0.063), (0.063, 0.043, 0.023), (0.142, 0.093, 0.052), (0.115, 0.056, 0.020))
    for ramp, werte in ((farbe, cs), (rau, [(v,) * 3 for v in (0.46, 0.70, 0.58, 0.92, 0.80, 0.55)])):
        m.link(uv.outputs[0], ramp.inputs[0])
        ramp.color_ramp.interpolation = "CONSTANT"
        for _ in range(4):
            ramp.color_ramp.elements.new(0.5)
        for i, e in enumerate(ramp.color_ramp.elements):
            e.position = max(0.0, i / 5 - 0.1)
        for e, c in zip(ramp.color_ramp.elements, werte):
            e.color = (*c, 1)
    licht = m.n("ShaderNodeSeparateColor")
    m.link(m.n("ShaderNodeAttribute", attribute_name="Licht").outputs[0], licht.inputs[0])
    stueck = m.math("FRACT", m.math("ADD", uv.outputs[1], m.math("MULTIPLY", stueckzahl(m), 0.61)), 0.0)
    hell = m.math("MULTIPLY", m.math("ADD", m.math("MULTIPLY", stueck, 0.75), 0.55), m.math("ADD", m.math("MULTIPLY", licht.outputs[0], 0.55), 0.45))
    m.link(m.mix("MULTIPLY", 1.0, farbe.outputs[0], hell), m.b.inputs["Base Color"])
    m.link(rau.outputs[0], m.b.inputs["Roughness"])
    nz, bump = m.n("ShaderNodeTexNoise"), m.n("ShaderNodeBump")      # Grübchen und Rauheit, im Spiel in KORN_HLSL gerechnet
    m.link(m.n("ShaderNodeNewGeometry").outputs["Position"], nz.inputs[0])
    nz.inputs[2].default_value, nz.inputs[3].default_value = 110, 4
    bump.inputs[0].default_value, bump.inputs[1].default_value = 0.6, 0.004
    m.link(nz.outputs[0], bump.inputs["Height"])
    m.link(bump.outputs[0], m.b.inputs["Normal"])
    return m.m


def flechte_mat():
    """Wie FLECHTE_HLSL in ae_deko.py: Farben daraus gelesen."""
    quelle = open(os.path.join(ROH, "..", "Content", "Python", "ae_deko.py"), encoding="utf-8").read().split("FLECHTE_HLSL", 1)[1]
    farben = [[tuple(float(x) for x in f.split(",")) for f in re.findall(r"float3\(([^)]*)\)", re.search(r"const float3 %s\[4\] = \{(.*?)\};" % n, quelle).group(1))] for n in ("Tief", "Mitte", "Licht")]
    m = Mat("flechte")
    uv = m.n("ShaderNodeSeparateXYZ")
    m.link(m.n("ShaderNodeUVMap").outputs[0], uv.inputs[0])
    pos = m.n("ShaderNodeNewGeometry").outputs["Position"]
    nz = m.n("ShaderNodeTexNoise")
    m.link(pos, nz.inputs[0])
    nz.inputs[2].default_value, nz.inputs[3].default_value = 60, 4
    art = m.math("FLOOR", uv.outputs[0], 0.0)
    ton = m.math("ADD", m.math("DIVIDE", m.math("SUBTRACT", m.math("SUBTRACT", uv.outputs[0], art), 0.1), 0.8), m.math("MULTIPLY", m.math("SUBTRACT", nz.outputs[0], 0.5), 0.5))
    c = None
    for i in range(4):
        r = m.n("ShaderNodeValToRGB")
        r.color_ramp.elements[0].position, r.color_ramp.elements[1].position = 0.05, 1.0
        r.color_ramp.elements.new(0.55)
        for e, f in zip(r.color_ramp.elements, (farben[0][i], farben[1][i], farben[2][i])):
            e.color = (*f, 1)
        m.link(ton, r.inputs[0])
        c = r.outputs[0] if c is None else m.mix("MIX", m.math("GREATER_THAN", art, i - 0.5), c, r.outputs[0])
    m.link(c, m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = 0.9
    m.b.inputs["Specular IOR Level"].default_value = 0.25
    bump = m.n("ShaderNodeBump")
    bump.inputs[0].default_value, bump.inputs[1].default_value = 0.6, 0.004
    m.link(nz.outputs[0], bump.inputs["Height"])
    m.link(bump.outputs[0], m.b.inputs["Normal"])
    return m.m


def polster_mat():
    """Wie POLSTER_HLSL in ae_deko.py: Farben daraus gelesen."""
    quelle = open(os.path.join(ROH, "..", "Content", "Python", "ae_deko.py"), encoding="utf-8").read()
    satt, hell, spitze, braun = (tuple(float(x) for x in re.search(r"const float3 %s = float3\(([^)]*)\)" % n, quelle).group(1).split(",")) for n in ("Satt", "Hell", "Spitze", "Braun"))
    m = Mat("polster")
    vc, sp = m.n("ShaderNodeAttribute", attribute_name="Moos"), m.n("ShaderNodeSeparateColor")
    m.link(vc.outputs[0], sp.inputs[0])
    uv = m.n("ShaderNodeSeparateXYZ")
    m.link(m.n("ShaderNodeUVMap").outputs[0], uv.inputs[0])
    zufall = stueckzahl(m)
    nz = m.n("ShaderNodeTexNoise")
    m.link(m.n("ShaderNodeNewGeometry").outputs["Position"], nz.inputs[0])
    nz.inputs[2].default_value, nz.inputs[3].default_value = 0.7, 1.5
    cl = m.n("ShaderNodeClamp")
    m.link(m.math("ADD", m.math("ADD", m.math("MULTIPLY", zufall, 0.25), m.math("MULTIPLY", sp.outputs[1], 0.65)), m.math("MULTIPLY", m.math("SUBTRACT", nz.outputs[0], 0.5), 1.6)), cl.inputs[0])
    c = m.mix("MIX", cl.outputs[0], satt, hell)
    c = m.mix("MIX", m.math("MULTIPLY", m.math("POWER", uv.outputs[1], 2.0), 0.55), c, spitze)
    c = m.mix("MIX", sp.outputs[2], c, braun)
    rippe = m.math("SUBTRACT", 1.0, m.math("MULTIPLY", m.math("ABSOLUTE", m.math("SUBTRACT", uv.outputs[0], 0.5)), 9.0))
    rp = m.n("ShaderNodeClamp")
    m.link(rippe, rp.inputs[0])
    c = m.mix("MULTIPLY", 1.0, c, m.math("ADD", m.math("MULTIPLY", rp.outputs[0], 0.25), 1.0))
    c = m.mix("MULTIPLY", 1.0, c, m.math("ADD", m.math("MULTIPLY", sp.outputs[0], 0.9), 0.1))
    m.link(c, m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = 0.55
    m.b.inputs["Specular IOR Level"].default_value = 0.3
    tr, mx = m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader")
    m.link(m.mix("MULTIPLY", 1.0, c, (1.5, 1.6, 0.6)), tr.inputs[0])
    mx.inputs[0].default_value = 0.35
    m.link(m.b.outputs[0], mx.inputs[1])
    m.link(tr.outputs[0], mx.inputs[2])
    m.link(mx.outputs[0], next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
    return m.m


def pressed(me, mw):
    """Blätter, die ins Glas ragen, legen sich an die Scheibe (im Spiel macht das der Eckenversatz in M_Deko_*). Draußen steht keine Scheibe."""
    if "--draussen" in sys.argv:
        return me, mw
    c = np.c_[coords(me), np.ones(len(me.vertices))] @ np.array(mw).T
    q, lim = c[:, :2].copy(), np.array([S["size"][0] / 2, S["size"][2] / 2]) - 0.02

    def rand(e):          # wie GLAS_HLSL
        return np.where(e < 0.1, 0.1 * np.exp((np.maximum(e, -0.8) - 0.1) / 0.1), e)
    if S.get("rund"):
        l = np.maximum(np.linalg.norm(q, axis=1), 1e-3)
        q *= ((S["rund"] - 0.02 - rand(S["rund"] - 0.02 - l)) / l)[:, None]
    else:
        q = lim - rand(lim - (rand(q + lim) - lim))
    if np.abs(q - c[:, :2]).max() < 1e-5:
        return me, mw
    c[:, :2] = q
    me = me.copy()
    me.vertices.foreach_set("co", c[:, :3].astype(np.float32).ravel())
    me.update()
    return me, Matrix()


def coords(me):
    a = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", a)
    return a.reshape(-1, 3).astype(np.float64)


for q in S["inst"]:
    name, key = S["meshes"][q[0]]
    if key not in mats:
        mats[key] = korn_mat() if key == "korn" else polster_mat() if key == "polster" else flechte_mat() if key == "flechte" else deko_mat(key)
    up = Vector((q[4], q[6], q[5])).normalized()
    rot = Vector((0, 0, 1)).rotation_difference(up).to_matrix().to_4x4() @ Matrix.Rotation(q[7], 4, "Z")
    me, mw = bpy.data.meshes["V_" + name], Matrix.Translation(B(q[1:4])) @ rot @ Matrix.Scale(q[8], 4)
    if key in LEAF and not (key == "polster" and q[8] < 0.4):      # kleine Polster am Glas nicht verformen: jede Kopie kostet Speicher
        me, mw = pressed(me, mw)
    if key in HOLZ:                    # erster Stoff Holz, zweiter Nadeln
        mats.setdefault(HOLZ[key], None)
        mats[HOLZ[key]] = mats[HOLZ[key]] or deko_mat(HOLZ[key])
        while len(me.materials) < 2:
            me.materials.append(None)
        me.materials[1] = mats[key]
        key = HOLZ[key]
    add(me, mw, mats[key], q[9])

# ---- Schalen, Teller, Läusepflanze
it = S["items"]
for k, n, key in (("1", "Zucker", "steine"), ("3", "Wasser", "felsen")):
    add(bpy.data.meshes["V_SM_Schale_" + n], Matrix.Translation(B(it[k][:3])), stein_mat(key, True))
    fl = simple("Fl" + n, (1.0, 0.80, 0.42) if n == "Zucker" else (0.95, 0.985, 0.98), 0.01, Transmission_Weight=1.0, IOR=1.33)
    add(bpy.data.meshes["V_SM_Spiegel_" + n], Matrix.Translation(B(it[k][:3]) + Vector((0, 0, -0.01))), fl)
add(bpy.data.meshes["V_SM_Teller"], Matrix.Translation(B(it["2"][:3]) + Vector((0, 0, -0.1))), stein_mat("steine", True))
pl = it["4"]
add(bpy.data.meshes["V_SM_Laeusepflanze"], Matrix.Translation(B(pl[:3])), deko_mat("trieb"))
add(bpy.data.meshes["V_SM_Laeusestiel"], Matrix.Translation(B(pl[:3])), deko_mat("stiel"))
black = simple("laus", (0.02, 0.025, 0.012), 0.45)
bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=0.06)
o0 = bpy.context.object
o0.data.materials.append(black)
for p in S["aphids"] if "--draussen" not in sys.argv else []:      # im Spiel sind es echte Laus-Formen (AntMeshKit), hier nur Platzhalter
    add(o0.data, Matrix.Translation(B(p)), None)
# Ameisen nur als Größenvergleich: drei Kugeln
for i, p in enumerate(S["ants"]):
    yaw = i * 2.4
    for dx, r, sz in ((0.13, 0.035, 1.2), (0.0, 0.03, 1.8), (-0.13, 0.055, 1.5)):
        add(o0.data, Matrix.Translation(B(p) + Vector((dx * math.cos(yaw), dx * math.sin(yaw), 0.0))) @ Matrix.Rotation(yaw, 4, "Z") @ Matrix.Diagonal((sz * r / 0.06, r / 0.06, r / 0.06, 1)), None)
bpy.data.objects.remove(o0)

# ---- Glas, Tisch
w, h, d = S["size"]
g = Mat("glas")
fr, gl, tp, mx = g.n("ShaderNodeFresnel"), g.n("ShaderNodeBsdfGlossy"), g.n("ShaderNodeBsdfTransparent"), g.n("ShaderNodeMixShader")
gl.inputs[1].default_value = 0.0
tp.inputs[0].default_value = (0.96, 0.985, 0.975, 1)
g.link(g.math("MULTIPLY", fr.outputs[0], 0.3), mx.inputs[0])
g.link(tp.outputs[0], mx.inputs[1])
g.link(gl.outputs[0], mx.inputs[2])
g.link(mx.outputs[0], next(n for n in g.t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
kante = simple("kante", (0.10, 0.36, 0.29), 0.1, Transmission_Weight=0.6)
t = 0.3
if S.get("rund"):           # Glaszylinder: Innen- und Außenwand, oben Schnittkante
    R = S["rund"]
    n = 128
    ring = [(math.cos(2 * math.pi * i / n), math.sin(2 * math.pi * i / n)) for i in range(n)]
    vv = [(r * x, r * y, z) for r, z in ((R, 0.0), (R, h), (R + t, h), (R + t, 0.0)) for x, y in ring]
    ff = [(k * n + i, k * n + (i + 1) % n, (k + 1) * n + (i + 1) % n, (k + 1) * n + i) for k in range(3) for i in range(n)]
    gm = bpy.data.meshes.new("rund")
    gm.from_pydata(vv, [], ff)
    gm.materials.append(g.m)
    gm.materials.append(kante)
    for i, p in enumerate(gm.polygons):
        p.use_smooth = not n <= i < 2 * n
        p.material_index = 1 if n <= i < 2 * n else 0
    add(gm, Matrix(), None)
for loc, dim in () if S.get("rund") else (((0, -d / 2 - t / 2, h / 2), (w + 2 * t, t, h)), ((0, d / 2 + t / 2, h / 2), (w + 2 * t, t, h)),
                 ((-w / 2 - t / 2, 0, h / 2), (t, d, h)), ((w / 2 + t / 2, 0, h / 2), (t, d, h))):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, scale=dim)
    ob = bpy.context.object
    ob.data.materials.append(g.m)
    ob.data.materials.append(kante)
    for p in ob.data.polygons:
        long = max(dim)
        if p.area < long * t * 1.2 and abs(p.normal.z) > 0.5:
            p.material_index = 1
bpy.ops.mesh.primitive_plane_add(size=160, location=(0, 0, -0.3))
hz = Mat("holz")
hv = hz.n("ShaderNodeVectorMath", operation="SCALE")
hz.link(hz.n("ShaderNodeNewGeometry").outputs[0], hv.inputs[0])
hv.inputs[3].default_value = 1 / 120
hz.link(hz.tex(os.path.join(ROH, "Texturen", "oak_wood_planks_diff_2k.jpg"), False, hv.outputs[0]).outputs[0], hz.b.inputs["Base Color"])
hz.b.inputs["Roughness"].default_value = 0.45
bpy.context.object.data.materials.append(hz.m)

for extra in filter(None, EXTRA.split(",")):
    exec(compile(open(extra, encoding="utf-8").read(), extra, "exec"))

# ---- Licht wie ae_aufbau.py (Unreal X hinten, Y rechts, Z oben)
wd = bpy.data.worlds.new("w")
sc.world = wd
wd.use_nodes = True
env = wd.node_tree.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(os.path.join(ROH, "Texturen", "zimmer_1k.hdr"))
bgn = next(n for n in wd.node_tree.nodes if n.type == "BACKGROUND")
wd.node_tree.links.new(env.outputs[0], bgn.inputs[0])
bgn.inputs[1].default_value = 0.8


def light(typ, loc, target, energy, col, **kw):
    ld = bpy.data.lights.new(typ, typ)
    ld.energy, ld.color = energy, col
    for k, v in kw.items():
        setattr(ld, k, v)
    o = bpy.data.objects.new(typ, ld)
    o.location = loc
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(o)


hoch = Vector((0, 0, S.get("erde", 12.0) - 12.0))        # Licht und Ansichten sind für 12 cm Erde notiert
# Lichtfarben sind lineare Werte schwarzer Körper gegenüber Weiß 6500 K, auf gleiche Helligkeit gebracht
LAMPE, LAMPE_F, FENSTER, SONNE, VON, WEICH, ZIMMER, WAND, TON = {
    # 5100 K, warme Sonne von rechts vorn, helleres Zimmer (ab VERSION 71, Sonne stärker und Lampe schwächer ab 80)
    "spiel": (78000, (1.29, 0.96, 0.69), 5.5, (1.0, 0.78, 0.55), (27, -36, 40), 3.0, 1.2, 0.8, (1.10, 1.0, 0.86)),
    # VERSION 67 bis 70: die Sonne kam in Unreal wegen vertauschter Farbwerte blau an
    "vorher": (90000, (1.35, 0.95, 0.63), 4.8, (0.515, 0.76, 1.0), (27, -36, 40), 2.5, 1.2, 0.8, (1.10, 1.0, 0.86)),
}[LICHT]
light("SPOT", Vector((-14, -26, 36)) + hoch, Vector((0, -d / 2, 9)) + hoch, LAMPE, LAMPE_F, spot_size=math.radians(76), spot_blend=0.6, shadow_soft_size=2.0)
light("SUN", Vector(VON) + hoch, hoch, FENSTER, SONNE, angle=math.radians(WEICH))
nt = wd.node_tree      # Kamera sieht das gedimmte Foto (M_Zimmer), beleuchtet wird mit dem Himmelslicht
lp, mr, ton = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeMapRange"), nt.nodes.new("ShaderNodeVectorMath")
mr.inputs[3].default_value, mr.inputs[4].default_value = ZIMMER, WAND
ton.operation = "MULTIPLY"
ton.inputs[1].default_value = TON
nt.links.new(lp.outputs["Is Camera Ray"], mr.inputs[0])
nt.links.new(mr.outputs[0], bgn.inputs[1])
nt.links.new(env.outputs[0], ton.inputs[0])
nt.links.new(ton.outputs[0], bgn.inputs[0])

cam = bpy.data.cameras.new("c")
co = bpy.data.objects.new("c", cam)
sc.collection.objects.link(co)
sc.camera = co
cam.clip_start = 0.1
VIEWS = {   # Ort, Ziel, Brennweite, Seitenverhältnis
    "vorne": ((0, -58, 14), (0, 0, 4.5), 50, 0.9),
    "schraeg": ((-19, -25, 30), (0, 0, 12.0), 42, 0.8),
    "oben": ((0, -3, 48), (0, 0.2, 12), 60, 0.66),
    "ganz": ((2.5, -38, 24.0), (0.3, 0, 12.9), 60, 0.60),
    "ueber": ((-9.0, -27, 26), (0.2, 0.2, 12.4), 48, 0.62),
    "drin": ((-3.6, -5.2, 13.7), (-2.6, 2.0, 13.3), 30, 0.62),
    "bach": ((5.0, -5.4, 15.2), (7.2, 2.4, 12.6), 32, 0.66),
    "fels": ((-5.2, -3.2, 14.6), (-4.6, 2.2, 13.4), 38, 0.66),
    "felsnah": ((-4.6, -3.2, 15.2), (-4.7, 2.2, 13.5), 48, 0.5625),
    "grasnah": ((-7.6, -7.4, 15.0), (-7.9, -3.4, 12.6), 48, 0.5625),
    "blume": ((-9.6, -1.6, 14.9), (-8.6, 3.2, 13.2), 60, 0.5625),
    "nah": ((-7.5, -7.0, 17.0), (-4.2, 1.4, 12.6), 40, 0.7),
    "nah2": ((3.0, -8.5, 16.5), (5.6, 0.8, 12.3), 38, 0.7),
    "teller": ((-4.6, -5.4, 14.3), (-5.95, -2.1, 12.4), 45, 0.65),
    "rand": ((-13.5, -9.5, 15.5), (-8.6, -4.6, 12.2), 45, 0.75),
    "nutzer3": ((3.0, -3.0, 14.6), (3.9, 0.6, 12.4), 40, 0.6),
    "boden": ((-5.2, -3.6, 14.2), (-3.3, -0.6, 11.6), 50, 0.8),
    "koerner": ((1.25, -3.75, 12.85), (1.42, -2.8, 11.97), 45, 0.62),
    "flach": ((1.55, -3.95, 12.22), (1.42, -2.8, 11.98), 60, 0.5),
    "schale": ((4.4, -3.4, 14.2), (5.1, -1.7, 12.3), 40, 0.7),
    "wasser": ((7.0, 0.55, 14.2), (7.15, 2.8, 11.85), 42, 0.62),
    "schacht": ((-0.75, -9.0, 11.2), (-0.80, -6.0, 11.1), 90, 0.8),
    "stein": ((3.1, -3.6, 14.4), (2.5, 0.6, 12.6), 50, 0.65),
    "platte": ((-5.0, -4.2, 16.0), (-5.3, 1.7, 12.9), 45, 0.65),
    "moos": ((-6.9, -5.6, 13.1), (-8.0, -3.4, 12.05), 60, 0.6),
    "moosnah": ((-7.75, -5.05, 12.62), (-8.35, -3.9, 12.12), 70, 0.6),
    "stiel": ((-1.2, -0.2, 15.6), (-1.95, 3.3, 14.2), 50, 1.3),
    "pflanze": ((-0.6, -6.5, 17.5), (-1.9, 3.3, 15.3), 42, 1.1),
}
sc.render.engine = "CYCLES"
sc.cycles.samples = PROBEN
sc.cycles.use_denoising = True
sc.cycles.transparent_max_bounces = 24
sc.cycles.max_bounces = 6
sc.view_settings.view_transform = "AgX"
sc.view_settings.look = "AgX - Medium High Contrast"
sc.view_settings.exposure += HELL
SCHARF = {"drin": (9.5, 5.0), "fels": (4.6, 11.0), "felsnah": (5.0, 16.0), "grasnah": (4.6, 16.0), "blume": (4.9, 16.0)}         # Schärfe-Abstand, Blende
sc.render.image_settings.file_format = "JPEG"
sc.render.image_settings.quality = 92
sc.render.use_persistent_data = True
for v in WANT:
    loc, tgt, f, asp = VIEWS[v]
    loc, tgt = Vector(loc) + hoch, Vector(tgt) + hoch
    co.location = loc
    co.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    cam.lens = f
    cam.dof.use_dof = v in SCHARF
    if v in SCHARF:
        cam.dof.focus_distance, cam.dof.aperture_fstop = SCHARF[v][0], SCHARF[v][1] * 0.1      # Maß 1 = 1 cm statt 1 m
    sc.render.resolution_x, sc.render.resolution_y = BREITE, int(BREITE * asp)
    if FILM:
        for i in range(AB, FILM):         # --ab N: abgebrochenen Lauf fortsetzen
            sc.render.filepath = "%s_%s_%03d.jpg" % (OUT, v, i)
            if not os.path.exists(sc.render.filepath):
                wind(i / FILM)
                bpy.ops.render.render(write_still=True)
        continue
    sc.render.filepath = OUT + "_" + v + ".jpg"
    bpy.ops.render.render(write_still=True)
    print("Bild", sc.render.filepath)
