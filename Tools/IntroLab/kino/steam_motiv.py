# -*- coding: utf-8 -*-
"""Titelmotiv für den Steam-Shop: Arbeiterin trägt ein Sandkorn vom Nesteingang weg, Zimmerlicht im Hintergrund.
  python3 steam_motiv.py ZIEL.exr BREITE HÖHE PROBEN BILDAUSSCHNITT
Bildausschnitte siehe KAMERA. Braucht dieselben Quellen wie der Film (README.md). Danach steam_grafik.py."""
import ast
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

HIER = os.environ.get("AE_KINO") or os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HIER)
bpy.ops.wm.read_factory_settings(use_empty=True)
import natur
import tier
from tier import Mat, nrm

ZIEL, BR, HO, PROBEN, WAHL = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
sc = bpy.context.scene
QU = os.path.join(HIER, "quellen")
ROH = os.environ.get("AE_ROHDATEN") or os.path.join(HIER, "..", "..", "..", "Unreal", "AntsEverywhere", "Rohdaten")
KACHEL, EINST, KOERNER = 13.0, 0, []
LOCH = (-.62, .34, .17)                                       # Nesteingang: Mitte x, y und Radius


def welle(x, y):
    r = np.random.default_rng(5); h = 0
    for k in range(26):
        f = .35 * 1.17 ** k; a, p = r.random(2) * 2 * math.pi
        h = h + .055 * f ** -1.0 * np.sin(x * f * math.cos(a) + y * f * math.sin(a) + p)
    return h


WELLE0 = float(welle(np.zeros(1), np.zeros(1))[0])


def hoch(x, y):
    """Kuppe des Auswurfs, dahinter fällt der Boden ab; am Eingang ein Trichter"""
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = .80 * np.exp(-(x * x / 5 + (y - .1) ** 2 / 1.7)) - 1.1 * (1 - np.exp(-((x / 3.2) ** 2 + (y / 2.2) ** 2))) + (welle(x, y) - WELLE0) * .8 - .235
    h = h + .21 * np.exp(-((x - .92) ** 2 / .22 + (y - .22) ** 2 / .16))      # zweite Kuppe rechts für die entgegenkommende Ameise
    d = np.hypot(x - LOCH[0], y - LOCH[1])
    h = h + .10 * np.exp(-((d - .36) / .15) ** 2)
    return h - 1.1 / (1 + np.exp(np.minimum((d - LOCH[2]) / .028, 50)))


def am_glas(x, z):
    return np.full(np.shape(x), 9.0), np.zeros(np.shape(x), bool)


def im_blick(p, r, weit=1.15):
    return np.hypot(p[:, 0] - LOCH[0], p[:, 1] - LOCH[1]) > LOCH[2] * .93


# Boden- und Körnerbau stammt aus dem Film; film3d.py läuft beim Einlesen los, darum nur die Funktionen übernehmen
NIMM = {"gitter_mesh", "tex", "erde", "streuen", "korn_form", "korn_mat", "Decke", "sand", "fasern"}
_q = ast.parse(open(os.path.join(HIER, "film3d.py"), encoding="utf-8").read())
exec(compile(ast.Module([k for k in _q.body if isinstance(k, (ast.FunctionDef, ast.ClassDef)) and k.name in NIMM], []), "film3d.py", "exec"))
SAND = [("quarz", dict(farben=[(.40, .32, .23), (.50, .43, .34), (.34, .25, .16), (.52, .47, .40)], rau=.35, glas=.3), False, 1.2, .05),
        ("ocker", dict(farben=[(.27, .17, .09), (.34, .24, .145), (.20, .12, .065), (.38, .30, .21)], rau=.7, sss=.1), False, 1.3, .12),
        ("dunkel", dict(farben=[(.045, .038, .034), (.09, .078, .07), (.15, .13, .115)], rau=.6), False, 1.35, .06),
        ("erde1", None, False, 1.1, .47), ("erde2", None, False, 1.35, .30)]


def ameise(Z, DE, ort, kurs, G=1.0, takt=0, korn=None, heben=0.0, fuehler=0.0, saat=0):
    """stehende Arbeiterin; takt 1/-1 = Dreifuß vorn/hinten, korn = Größe des getragenen Korns, heben = Kopf und Brust angehoben"""
    r = np.random.default_rng(saat)
    a = math.radians(kurs); f0 = np.array([math.cos(a), math.sin(a), 0.]); s = np.array([math.sin(a), -math.cos(a), 0.])
    o = np.array([*ort, 0.]); HIP = [(.0165, -.020, .040), (.020, -.019, .005), (.019, -.018, -.024)]
    FUSS = [(.100, .160), (.150, .000), (.115, -.205)]
    fu = []
    for k in range(6):
        sd, p = (-1 if k < 3 else 1), k % 3
        v = .030 * takt * (1 if (k in (0, 2, 4)) else -1) + r.normal(0, .008)
        q = o + s * sd * (FUSS[p][0] + r.normal(0, .006)) * G + f0 * (FUSS[p][1] + v) * G
        q[2] = float(DE(DE.fuss, q[0], q[1])) + .003 * G
        fu.append(q)
    fu = np.array(fu)
    vorn, hint = fu[[0, 3]].mean(0), fu[[2, 5]].mean(0)
    f = nrm(vorn - hint); f = nrm(f * .6 + f0 * .4 + np.array([0, 0, heben]))
    u = nrm(np.array([0, 0, 1.]) - f * f[2]); s = np.cross(f, u)
    b = o.copy(); b[2] = fu[:, 2].mean() + .074 * G
    boden = float(DE(DE.leib, *(o - f0 * .17 * G)[:2]))
    kf = nrm(f + np.array([0, 0, .05 - .10])); ka = nrm(np.array([0, 0, 1.]) - kf * kf[2])
    H = b + (f * .113 + u * .004) * G
    L = b - f0 * .168 * G; L[2] = max(b[2] - .018 * G, boden + .040 * G)
    gel = []
    for k in range(6):
        sd, p = (-1 if k < 3 else 1), k % 3
        h = b + (s * sd * HIP[p][0] + u * HIP[p][1] + f * HIP[p][2]) * G
        m = (h + fu[k]) * .5; m[2] = b[2] + (.055 if p < 2 else .060) * G
        gel += [h, m, fu[k]]
    ks = np.cross(kf, ka)
    for sd in (-1, 1):
        w = fuehler * sd + r.normal(0, .06)
        an = H + (ks * sd * .0165 + ka * .024 + kf * .0165) * G
        kn = an + (ks * sd * (.050 + .02 * w) + ka * (.034 + .02 * w) + kf * .085) * G
        sp = kn + (ks * sd * (.020 + .03 * w) + ka * (-.040 + .035 * w) + kf * .092) * G
        gel += [an, kn, sp]
    e = lambda v: np.array([v], float)
    t = dict(art="A", g=G, kopf=e(H), brust=e(b), leib=e(L), auf=e(u), vor=e(f), kopfvor=e(kf), kopfauf=e(ka), gelenke=np.array(gel)[None], luft=np.zeros((1, 1)))
    if korn:
        t["kiefer"] = .30
    for n, l in tier.ameise_teile(t):
        Z.setze(n, l)
    if korn:
        ko = korn_form(43, False, 1.15, korn_mat("getragen", farben=[(.66, .36, .14), (.66, .36, .14)], rau=.24, glas=.6, sss=.1))
        ko.location = H + (kf * (.083 + korn * .34) - ka * .006) * G
        ko.scale = [korn * G] * 3; ko.rotation_euler = (.4, .9, 2.1)
    return H


def licht():
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    nt = w.node_tree; bg = next(n for n in nt.nodes if n.type == "BACKGROUND")
    env = nt.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(os.path.join(ROH, "Texturen", "zimmer_1k.hdr"))
    warm = nt.nodes.new("ShaderNodeMix"); warm.data_type, warm.blend_type = "RGBA", "MULTIPLY"; warm.inputs[0].default_value = 1
    nt.links.new(env.outputs[0], warm.inputs[6]); warm.inputs[7].default_value = (.25, .215, .17, 1)
    # Die Kamera sieht statt des Zimmerfotos nur dessen Lampenschein: warmer Fleck hinter der Ameise, sonst dunkel (Platz für den Schriftzug)
    tc, dt, rp = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeVectorMath"), nt.nodes.new("ShaderNodeValToRGB")
    az, el, weit = (math.radians(float(v)) for v in os.environ.get("AE_SCHEIN", "117,1,26").split(","))
    dt.operation = "DOT_PRODUCT"; dt.inputs[1].default_value = (math.cos(az) * math.cos(el), math.sin(az) * math.cos(el), math.sin(el))
    ac = nt.nodes.new("ShaderNodeMath"); ac.operation = "ARCCOSINE"; dv = nt.nodes.new("ShaderNodeMath"); dv.operation = "DIVIDE"; dv.inputs[1].default_value = weit
    nt.links.new(tc.outputs["Generated"], dt.inputs[0]); nt.links.new(dt.outputs["Value"], ac.inputs[0]); nt.links.new(ac.outputs[0], dv.inputs[0]); nt.links.new(dv.outputs[0], rp.inputs[0])
    e = rp.color_ramp; e.interpolation = "B_SPLINE"
    for q, c in ((0, (1.05, .56, .23)), (.18, (.72, .33, .115)), (.42, (.24, .098, .036)), (.70, (.055, .023, .011)), (1, (.016, .0085, .0060))):
        x = e.elements.new(q) if q not in (0, 1) else e.elements[0 if q == 0 else -1]; x.color = (*c, 1)
    lp, mx = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeMix"); mx.data_type = "RGBA"
    nt.links.new(lp.outputs["Is Camera Ray"], mx.inputs[0]); nt.links.new(warm.outputs[2], mx.inputs[6]); nt.links.new(rp.outputs[0], mx.inputs[7]); nt.links.new(mx.outputs[2], bg.inputs[0])
    bg.inputs[1].default_value = 1
    # Lampe hinten links oben: Lichtsaum um die Ameise, das Korn leuchtet durch; Fenster vorne rechts: weiches kühles Gegenlicht
    for n, ort, kraft, gr, farbe in (("lampe", (-6, 8, 7), 26000, 1.5, (1, .74, .46)), ("fenster", (8, -9, 7), 480, 5, (.72, .84, 1)), ("saum", (9, 7, 4), 9000, 1.2, (1, .82, .60))):
        if n == "fenster":
            l = bpy.data.lights.new(n, "AREA"); l.energy, l.size, l.color = kraft, gr, farbe
        else:                                                 # enger Lichtkegel: der Hintergrund bleibt dunkel, dort steht der Schriftzug
            l = bpy.data.lights.new(n, "SPOT"); l.energy, l.shadow_soft_size, l.color = kraft * 4, gr / 2, farbe; l.spot_size, l.spot_blend = math.radians(19), 1
        o = bpy.data.objects.new(n, l); o.location = ort; o.rotation_euler = (Vector((0, 0, .5)) - o.location).to_track_quat("-Z", "Y").to_euler()
        o.visible_camera = False; sc.collection.objects.link(o)


def gruen():
    """Moos und Kräuter weiter hinten, unscharf"""
    r = np.random.default_rng(3)
    mm = natur.lade("moss_01", [x + "_LOD0" for x in "abcdefgh"], natur.scan_mat("moss_01", 0, .40, .75, 1.0, (1.0, 1.15, .5)), 0)
    kr = natur.lade("weed_plant_02", [x + "_LOD0" for x in "abcde"], natur.scan_mat("weed_plant_02", 0, .35))
    print("moos", len(mm), "kraut", len(kr), flush=True)
    for L, n, g0, g1, y0, y1 in ((mm, 60, .8, 1.5, 3.6, 11), (kr, 3, 3.0, 4.5, 9, 14)):
        for i in range(n if L else 0):
            me, gr = L[r.integers(len(L))]
            x, y = r.uniform(-9, 9), r.uniform(y0, y1)
            o = bpy.data.objects.new("gruen", me); sc.collection.objects.link(o)
            o.matrix_world = Matrix.Translation((x, y, float(hoch(x, y)) - .05)) @ Matrix.Rotation(r.random() * 6.28, 4, "Z") @ Matrix.Scale(r.uniform(g0, g1) / gr, 4)


#            Kamera-Ort            Blickpunkt           Bildbreite in Grad
KAMERA = {"breit": ((.66, -1.50, .80), (.15, .0, .690), 25),
          "sehrbreit": ((.66, -1.50, .80), (.25, .0, .685), 39),
          "quer": ((.66, -1.50, .80), (.25, .0, .735), 39),
          "hoch": ((.66, -1.50, .80), (.06, .0, .775), 20)}

licht()
E = erde()
g = np.arange(-3, 3, .014); gitter_mesh("nah", g, g, E)
wx = np.arange(-40, 40, .16); X, Y = np.meshgrid(wx, wx); gitter_mesh("fern", wx, wx, E, loch=((np.abs(X) < 2.7) & (np.abs(Y) < 2.7)) * .8)
v = float(os.environ.get("AE_MENGE", "1"))
n = sand((0, 0), 2.1, int(260000 * v), .010, .045, 1) + sand((0, 0), 2.6, int(9000 * v), .035, .085, 2, lambda x, y: (np.hypot(x, y) > .16) * 1.0)
n += sand((0, 1.5), 7, int(160000 * v), .016, .07, 3) + sand((0, 2), 8, 900, .10, .26, 4, lambda x, y: (np.hypot(x, y) > 2.2) * 1.0)
fasern((0, .5), 4, 160, 6)
print("Körner", n, "Höhe", hoch(0, 0), hoch(.3, -.7), flush=True)
gruen()
DE = Decke(); Z = tier.Zoo(sc.collection)
KOPF = ameise(Z, DE, (0, 0), float(os.environ.get("AE_KURS", "-30")), 1.0, 1, korn=.064, heben=.14, fuehler=.55, saat=1)
for i, (ort, kurs, takt) in enumerate((((.70, .24), 200, -1), ((1.75, .30), 188, 1), ((-1.15, .30), -15, 1))):
    ameise(Z, DE, ort, kurs, 1.0, takt, saat=20 + i)

ort, ziel, grad = KAMERA[WAHL]
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
co.location = ort; ri = Vector(ziel) - co.location; co.rotation_euler = ri.to_track_quat("-Z", "Y").to_euler()
cam.sensor_fit, cam.angle, cam.clip_start = "HORIZONTAL", math.radians(grad), .02
cam.dof.use_dof = True; cam.dof.focus_distance = (Vector(KOPF) - co.location).dot(ri.normalized())
# Schärfentiefe wie beim Makro: Öffnung in cm fest, unabhängig vom Bildausschnitt
oeff = float(os.environ.get("AE_OEFFNUNG", ".038"))
cam.dof.aperture_fstop = (cam.lens / 1000) / (oeff)
cam.dof.aperture_blades = 9

sc.render.engine = "CYCLES"; c = sc.cycles
c.samples, c.use_denoising, c.max_bounces, c.transparent_max_bounces = PROBEN, True, 7, 40
c.diffuse_bounces, c.glossy_bounces, c.transmission_bounces = 3, 3, 8
c.use_adaptive_sampling, c.adaptive_threshold, c.sample_clamp_indirect = True, .015, 6
c.caustics_reflective = c.caustics_refractive = False
sc.render.resolution_x, sc.render.resolution_y = BR, HO
f = sc.render.image_settings; f.file_format, f.color_depth, f.color_mode, f.exr_codec = "OPEN_EXR", "16", "RGB", "DWAA"
sc.render.filepath = ZIEL
bpy.ops.render.render(write_still=True)
import cv2

import entwickeln
cv2.imwrite(ZIEL[:-4] + ".jpg", entwickeln.bild(entwickeln.lesen(ZIEL), 1, .8)[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 97])
