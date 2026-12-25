# -*- coding: utf-8 -*-
"""Der Hochzeitsflug als vorgerechneter Film (Blender Cycles) mit den Film-Ameisen aus tier.py.
  python3 quellen.py; python3 ../../Deko/quellen_laden.py; ../build/introlab ../out wiese
  python3 film3d.py ZIEL VON BIS [--breite 1280] [--proben 24] [--schritt 1] [--teil 0 --teile 1] [--faeden 0]
VON, BIS = Sekunden innerhalb EINER Einstellung (Schnitte bei 13, 25, 38, 54.5). Schreibt lineare EXR-Bilder b_00000.exr (24 je Sekunde);
fertig entwickelt werden sie mit entwickeln.py."""
import json
import math
import os
import subprocess
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

HIER = os.path.dirname(os.path.abspath(__file__))
LAB = os.path.join(HIER, "..")
ROH = os.environ.get("AE_ROHDATEN") or os.path.join(LAB, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten")          # der freigegebene Film steht auf den Pflanzen aus f0c0f8e
QU = os.path.join(HIER, "quellen")
arg = sys.argv[1:]


def opt(name, d):
    if name in arg:
        i = arg.index(name); v = arg[i + 1]; del arg[i:i + 2]
        return type(d)(v)
    return d


OHNE = opt("--ohne", "")                # Teile weglassen, um Rechenzeit zu messen: fell, unschaerfe
BREITE, PROBEN, SCHRITT = opt("--breite", 1280), opt("--proben", 24), opt("--schritt", 1)
BLEND = opt("--blend", "")              # statt zu rechnen alles in EINE .blend-Datei packen (für rechnen.py auf einem Rechner mit Grafikkarte)
TEIL, TEILE, FAEDEN = opt("--teil", 0), opt("--teile", 1), opt("--faeden", 0)
ZIEL, VON, BIS = os.path.abspath(arg[0]), float(arg[1]), float(arg[2])
RATE = 24
SCHNITTE = [0, 13, 25, 38, 54.5, 66.01]
EINST = max(i for i in range(5) if SCHNITTE[i] <= VON + 1e-6)       # 0 Nest, 1 Halm, 2 Luft, 3 Landung, 4 Glas
bpy.ops.wm.read_factory_settings(use_empty=True)
import ameise as A
import natur
import tier
from tier import B, Bv, Mat, dot, nrm

sc = bpy.context.scene
OUT = os.path.join(LAB, "out")
os.makedirs(ZIEL, exist_ok=True)
rng = np.random.default_rng(5 + EINST)

# ------------------------------------------------------------------ Bewegungsdaten (2 Zeilen je Bild, ein Bild Rand)
F0, F1 = int(round(VON * RATE)), int(round(BIS * RATE))
t0, t1 = SCHNITTE[EINST] + .001, SCHNITTE[EINST + 1] - .02          # immer die ganze Einstellung: sonst liegt in einer Probe anderes am Boden als im Film
tmp = os.path.join(ZIEL, "daten_%d_%d_%d" % (F0, F1, TEIL)); os.makedirs(tmp, exist_ok=True)
subprocess.run([os.path.join(LAB, "build", "introlab"), tmp, "kino", str(t0), str(t1), str(RATE * 2)], check=True)
K = json.load(open(os.path.join(tmp, "kino.json")))
S = json.load(open(os.path.join(OUT, "wiese.json")))
os.remove(os.path.join(tmp, "kino.json"))
ZT = np.array([k["t"] for k in K]); ZF = ZT * RATE
CAM = np.array([k["cam"] for k in K])
FOK = np.array([k["focus"] for k in K])
CP, CZ = B(CAM[:, :3]), B(CAM[:, 3:])
if EINST == 4:                                    # eigene Fahrt seitlich neben dem Glas her: von vorn sah man nur den Ring der Öffnung, wie eine Lupe
    _x = nrm(B(np.array([S["tube"][3:6]])))[0]; _q = np.cross([0, 0, 1.], _x); _q /= np.linalg.norm(_q); _o = B(np.array([S["tube"][:3]]))[0]
    _u = np.clip((ZT - SCHNITTE[4]) / 11.5, 0, 1); _u = (_u * _u * (3 - 2 * _u) * .6 + _u * .4)[:, None]
    _von, _bis = (json.loads(os.environ["GLASFAHRT"]) if os.environ.get("GLASFAHRT") else [[19.2, -5.4, 1.35], [11.8, -5.8, 1.10]])
    _k = np.array(_von) * (1 - _u) + np.array(_bis) * _u
    CP = _o + _x * _k[:, :1] + _q * _k[:, 1:2] + np.array([0, 0, 1.]) * _k[:, 2:3]
    _t = B(np.array([k["tiere"]["1"][11:14] for k in K])); _l = ((_t - _o) @ _x)[:, None]
    CZ = _o + _x * (_l - .5 - 1.7 * _u) + np.array([0, 0, 1.]) * (-.10 - .12 * _u)
CD = nrm(CZ - CP)
if EINST in (0, 3, 4):                            # scharf auf Kopf und Brust der Jungkönigin, sobald sie im Bild ist
    _k = np.array([k["tiere"]["1"][8:14] if "1" in k["tiere"] else [np.nan] * 6 for k in K]).reshape(-1, 2, 3)
    _p = B(_k[:, 0] * .6 + _k[:, 1] * .4) - CP; _a = (_p * CD).sum(1); _n = np.linalg.norm(_p - CD * _a[:, None], axis=1)
    _w = np.nan_to_num(np.clip((_a * math.tan(math.radians(K[0]["fov"]) * .5) * 1.1 - _n) / 1.0, 0, 1)) * (np.nan_to_num(_a) > 1)
    if len(_w) > 60:
        _w = np.convolve(np.pad(_w, 24, mode="edge"), np.ones(49) / 49, "valid")
    if EINST == 0:                               # davor liegt der gedachte Zielpunkt unter der Erde, das ganze Bild wäre unscharf: auf die Tiere am Boden scharf stellen
        _x, _y = [0, 20, 48, 77, 90], [7.4, 7.2, 6.9, 6.25, 6.4]
        _s = np.clip((ZF - 90) / 35, 0, 1); _s = _s * _s * (3 - 2 * _s)
        FOK = FOK * (1 - _w) + np.nan_to_num(_a) * _w
        FOK = np.interp(ZF, _x, _y) * (1 - _s) + FOK * _s
    else:
        FOK = FOK * (1 - _w) + np.nan_to_num(_a) * _w
# Bildausschnitt: Makro-Nähe wie in einem Trailer. Sobald die Jungkönigin im Bild ist, rückt die lange Brennweite heran und die Kamera führt sie.
FOV = math.radians(K[0]["fov"])
_k = np.array([k["tiere"]["1"][8:17] if "1" in k["tiere"] else [np.nan] * 9 for k in K]).reshape(-1, 3, 3)
_m = B(_k[:, 0] * .3 + _k[:, 1] * .5 + _k[:, 2] * .2) - CP; _a = (_m * CD).sum(1); _n = np.linalg.norm(_m - CD * _a[:, None], axis=1)
_w = np.nan_to_num(np.clip((_a * math.tan(FOV * .5) * 1.15 - _n) / 1.2, 0, 1)) * (np.nan_to_num(_a) > 1)
_g = 30 if len(_w) > 90 else 0                    # weich über gut eine Sekunde
if _g:
    _w = np.convolve(np.pad(_w, _g, mode="edge"), np.hanning(2 * _g + 3)[1:-1] / np.hanning(2 * _g + 3).sum(), "valid")
_i = np.where(np.isfinite(_a), np.arange(len(_a)), 0); _i = np.maximum.accumulate(_i)
_v = nrm(np.nan_to_num(_m[_i]) + CD * 1e-6)
if _g:
    _v = np.stack([np.convolve(np.pad(_v[:, c], 9, mode="edge"), np.ones(19) / 19, "valid") for c in range(3)], 1)
CD = nrm(CD * (1 - .72 * _w[:, None]) + _v * .72 * _w[:, None])
ZOOM = (.80 + .40 * _u[:, 0]) if EINST == 4 else 1 + ({0: .64, 1: .92, 2: .70, 3: .62, 4: .80}[EINST] - 1) * _w
FP = CP + CD * FOK[:, None]                       # scharfer Punkt


def im_blick(p, r, weit=1.15):
    """sieht die Kamera irgendwann die Kugel p, r (N, 3), (N,)? Schatten und Nähe zählen mit"""
    p = np.atleast_2d(p); r = np.broadcast_to(r, (len(p),))
    ok = np.zeros(len(p), bool)
    for i in list(range(0, len(CP), max(1, len(CP) // 10))) + [len(CP) - 1]:
        v = p - CP[i]; l = np.linalg.norm(v, axis=1)
        w = np.arccos(np.clip((v @ CD[i]) / np.maximum(l, 1e-6), -1, 1))
        ok |= (w < FOV * .5 * weit + np.arctan2(r, np.maximum(l, 1e-6))) | (l < 1.5 * r) | (np.linalg.norm(p - FP[i], axis=1) < 4 + 2 * r)
    return ok


# ------------------------------------------------------------------ Boden: Höhe des Films + feines Relief aus dem Erd-Scan
KACHEL, RELIEF = 13.0, .30
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
_d = np.asarray(Image.open(os.path.join(QU, "brown_mud_dry_Displacement.png")).convert("I;16")).astype(np.float32)[::2, ::2]
_d = (_d - _d.mean()) / 65535.0
_d = _d / (np.percentile(_d, 98) - np.percentile(_d, 2)) * RELIEF


def relief(x, z):
    """cm über Film::Ground; gleiche Lage wie das Foto (u = x / Kachel, v = z / Kachel, v nach oben)"""
    n = _d.shape[0]
    u = (np.asarray(x) / KACHEL % 1) * n; v = ((1 - np.asarray(z) / KACHEL) % 1) * n
    i, j = np.floor(u).astype(int), np.floor(v).astype(int); a, b = u - i, v - j
    g = lambda jj, ii: _d[jj % n, ii % n]
    h = (g(j, i) * (1 - a) + g(j, i + 1) * a) * (1 - b) + (g(j + 1, i) * (1 - a) + g(j + 1, i + 1) * a) * b
    if EINST == 0:                                             # der Auswurf am Nest ist lose Erde ohne Risse
        h = h * np.clip(np.hypot(x, z) / 4 - .9, .25, 1)
    return h


def boden_gitter(x0, z0, x1, z1, d):
    subprocess.run([os.path.join(LAB, "build", "introlab"), tmp, "hoehe", *map(str, (x0, z0, x1, z1, d))], check=True)
    h = np.fromfile(os.path.join(tmp, "hoehe.bin"), np.float32)
    nx = int(math.floor((x1 - x0) / d + 1e-6)) + 1
    return h.reshape(-1, nx)


class Hoehe:
    def __init__(s, x0, z0, x1, z1, d):
        s.x0, s.z0, s.d = x0, z0, d
        s.h = boden_gitter(x0, z0, x1, z1, d)

    def __call__(s, x, z):
        u = np.clip((np.asarray(x) - s.x0) / s.d, 0, s.h.shape[1] - 1.001); v = np.clip((np.asarray(z) - s.z0) / s.d, 0, s.h.shape[0] - 1.001)
        i, j = u.astype(int), v.astype(int); a, b = u - i, v - j
        return (s.h[j, i] * (1 - a) + s.h[j, i + 1] * a) * (1 - b) + (s.h[j + 1, i] * (1 - a) + s.h[j + 1, i + 1] * a) * b


GRUND = Hoehe(-64, -26, 47, 74, .1)
_ta, _tb = np.array(S["tube"][:3]), np.array(S["tube"][3:6])


def am_glas(x, z):
    """Abstand quer zur Achse des Reagenzglases, liegt der Punkt längs neben dem Glas?"""
    dx, dz = np.asarray(x) - _ta[0], np.asarray(z) - _ta[2]
    a = dx * _tb[0] + dz * _tb[2]
    return np.abs(dx * _tb[2] - dz * _tb[0]), (a > -.3) & (a < 14.1)


def bett(a, q):
    """Höhe des Sandbetts im Glas über der Rohrachse; a = längs, q = quer; läuft zur Öffnung hin aus"""
    a, q = np.asarray(a, float), np.asarray(q, float); u = np.clip((a - 12.9) / 1.0, 0, 1)
    return -.690 + .016 * np.sin(a * 1.3 + .6) * (1 + 1.5 * q) + .009 * np.sin(a * 2.3 + 1.7 * q) + .006 * np.sin(a * 6.1 + 5 * q + 1) + .004 * np.sin(a * 13.7 - 9 * q) + .03 * q * q - .115 * u * u * (3 - 2 * u)


def hoch(x, z):
    """Bodenhöhe; unter dem Glas drückt es die Erde weg"""
    h = GRUND(x, z) + relief(x, z)
    d, da = am_glas(x, z)
    return np.where(da & (d < .86), np.minimum(h, _ta[1] - np.sqrt(np.maximum(.875 ** 2 - d * d, 0)) - .030), h)


def gitter_mesh(name, x, z, mat, loch=None):
    """Höhenfeld auf dem Rechteckgitter x, z (Blender: x, y)"""
    X, Z = np.meshgrid(x, z)
    H = hoch(X, Z)
    if loch is not None:
        H = H - loch
    v = np.stack([X, Z, H], -1).reshape(-1, 3).astype(np.float32)
    n, m = len(z), len(x)
    j, i = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    a = (j * m + i).ravel()
    q = np.stack([a, a + 1, a + m + 1, a + m], 1).astype(np.int32)
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(v)); me.vertices.foreach_set("co", v.ravel())
    me.loops.add(q.size); me.loops.foreach_set("vertex_index", q.ravel())
    me.polygons.add(len(q)); me.polygons.foreach_set("loop_start", np.arange(len(q), dtype=np.int32) * 4)
    me.polygons.foreach_set("use_smooth", np.ones(len(q), bool))
    me.update(); me.materials.append(mat)
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o)
    return o


def tex(m, pfad, daten, vec):
    n = m.n("ShaderNodeTexImage"); n.image = bpy.data.images.load(pfad, check_existing=True)
    n.image.colorspace_settings.name = "Non-Color" if daten else "sRGB"
    if vec is not None:
        m.l(vec, n.inputs[0])
    return n


def erde(name="erde"):
    m = Mat(name)
    pos = m.n("ShaderNodeNewGeometry").outputs["Position"]
    v = m.n("ShaderNodeVectorMath", operation="SCALE"); m.l(pos, v.inputs[0]); v.inputs["Scale"].default_value = 1 / KACHEL
    p = os.path.join(QU, "brown_mud_dry_")
    def kasten(datei, roh, k):                                 # von drei Seiten, sonst ziehen steile Hänge das Bild zu Fell
        x = tex(m, p + datei, roh, k); x.projection, x.projection_blend = "BOX", .35
        return x.outputs[0]
    col = kasten("Diffuse.jpg", False, v.outputs[0])
    v2 = m.n("ShaderNodeVectorMath", operation="SCALE"); m.l(pos, v2.inputs[0]); v2.inputs["Scale"].default_value = 1 / (KACHEL * .31)
    fein = kasten("Diffuse.jpg", False, v2.outputs[0])
    fg = m.n("ShaderNodeRGBToBW"); m.l(fein, fg.inputs[0])
    gf = m.math("ADD", .55, m.math("MULTIPLY", fg.outputs[0], 2.6))
    cc = m.n("ShaderNodeCombineColor"); [m.l(gf, cc.inputs[k]) for k in range(3)]
    col = m.mix(.75, col, cc.outputs[0], "MULTIPLY")
    feucht = m.noise(pos, .16, 4); dk_ = .55 if EINST in (3, 4) else 1.0
    col = m.mix(1.0, col, m.ramp(feucht, [(.35, tuple(x * dk_ for x in (.200, .174, .152))), (.65, tuple(x * dk_ for x in (.370, .335, .300)))]), "MULTIPLY")
    m.l(col, m.b.inputs["Base Color"])
    ro = kasten("Rough.jpg", True, v.outputs[0])
    m.l(m.math("ADD", m.math("MULTIPLY", ro, .5), .42), m.b.inputs["Roughness"])
    m.b.inputs["Specular IOR Level"].default_value = .12
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .45 if EINST < 3 else .9; bu.inputs["Distance"].default_value = .012 if EINST < 3 else .022
    m.l(m.math("ADD", fg.outputs[0], m.math("MULTIPLY", m.noise(pos, 60, 5, .7), .35)), bu.inputs["Height"])
    m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


# ------------------------------------------------------------------ Streuen: ein Netz aus Vierecken, je Viereck eine Kopie
def streuen(form, p, groesse, auf=None, saat=0):
    """form = Objekt, p (N, 3) Blender, groesse (N,); beliebig gedreht oder mit auf (N, 3) als Hochachse"""
    r = np.random.default_rng(saat); N = len(p)
    if N == 0:
        return
    n = nrm(r.normal(size=(N, 3))) if auf is None else nrm(auf)
    t = nrm(np.cross(n, nrm(r.normal(size=(N, 3))))); b = np.cross(n, t)
    s = np.asarray(groesse)[:, None] * .5             # Kantenlänge = Größe
    v = np.stack([p - t * s - b * s, p + t * s - b * s, p + t * s + b * s, p - t * s + b * s], 1).reshape(-1, 3).astype(np.float32)
    me = bpy.data.meshes.new("streu")
    me.vertices.add(N * 4); me.vertices.foreach_set("co", v.ravel())
    me.loops.add(N * 4); me.loops.foreach_set("vertex_index", np.arange(N * 4, dtype=np.int32))
    me.polygons.add(N); me.polygons.foreach_set("loop_start", np.arange(N, dtype=np.int32) * 4)
    me.update()
    o = bpy.data.objects.new("streu", me); sc.collection.objects.link(o)
    o.instance_type, o.use_instance_faces_scale, o.instance_faces_scale = "FACES", True, 1.0
    o.show_instancer_for_render = False
    form.parent = o


def korn_form(saat, eckig, lang, mat):
    """Sandkorn/Krümel, Größe ~1"""
    r = np.random.default_rng(saat)
    if eckig:                                        # Bruchstück: verschnittene Flächen mit abgeriebenen Kanten, flachen Muschelbrüchen und Grübchen
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=1); o = bpy.context.object; me = o.data; n = len(me.vertices)
        v = np.empty(n * 3, np.float32); me.vertices.foreach_get("co", v); e = nrm(v.reshape(-1, 3))
        fl = nrm(r.normal(size=(15, 3))); ab = r.uniform(.66, 1.0, 15)
        rad = ((np.maximum(e @ fl.T, 1e-3) / ab) ** 30).sum(1); rad = (rad + .88 ** 30) ** (-1 / 30)
        for k, a, br in ((9, -.05, 5), (40, .022, 30), (170, -.012, 130), (420, .006, 380)):
            c = nrm(r.normal(size=(k, 3))); rad = rad + a * (np.exp(-((e[:, None] - c[None]) ** 2).sum(-1) * br) * r.uniform(.3, 1, k)).sum(1)
        me.vertices.foreach_set("co", (e * rad[:, None] * [lang * .44, .44, .37]).astype(np.float32).ravel()); me.update()
    else:                                            # Erdkrümel: knubbelig
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=.5); o = bpy.context.object
        me = o.data; n = len(me.vertices); v = np.empty(n * 3, np.float32); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3)
        e = nrm(v); d = np.zeros(n)
        for k, a in ((14, .20), (60, .07), (260, .028)):
            c = nrm(r.normal(size=(k, 3))); w = r.normal(size=k)
            d += a * (np.exp(-((e[:, None] - c[None]) ** 2).sum(-1) * k * .35) * w).sum(1)
        v = e * (.45 * (1 + d))[:, None] * [lang, 1, .85]
        me.vertices.foreach_set("co", v.astype(np.float32).ravel()); me.update()
    for f in o.data.polygons:
        f.use_smooth = True
    o.data.materials.append(mat)
    return o


def korn_mat(name, farben, rau, glas=0.0, sss=0.0):
    m = Mat(name)
    r = m.n("ShaderNodeObjectInfo").outputs["Random"]
    tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    k = len(farben)
    c = m.ramp(r, [(i / max(1, k - 1), f) for i, f in enumerate(farben)])
    n = m.noise(tc, 5, 5, .65)
    g = m.math("ADD", .55, m.math("MULTIPLY", n, .9))
    cc = m.n("ShaderNodeCombineColor"); [m.l(g, cc.inputs[i]) for i in range(3)]
    m.l(m.mix(1, c, cc.outputs[0], "MULTIPLY"), m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = rau
    m.b.inputs["Transmission Weight"].default_value = glas
    m.b.inputs["Subsurface Weight"].default_value = sss
    m.b.inputs["Subsurface Radius"].default_value = (.9, .75, .6)          # der Standard streut rot: rosa Steinchen
    m.b.inputs["Subsurface Scale"].default_value = .02
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .5; bu.inputs["Distance"].default_value = .06
    m.l(m.noise(tc, 9, 6, .7), bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


SAND = [("quarz", dict(farben=[(.36, .285, .20), (.43, .355, .265), (.31, .23, .15), (.42, .36, .29)], rau=.36, glas=.45), True, 1.2, .03),
        ("ocker", dict(farben=[(.27, .17, .09), (.34, .24, .145), (.20, .12, .065), (.38, .30, .21)], rau=.7, sss=.1), True, 1.3, .06),
        ("dunkel", dict(farben=[(.045, .038, .034), (.09, .078, .07), (.15, .13, .115)], rau=.6), True, 1.35, .05),
        ("erde1", None, False, 1.1, .54), ("erde2", None, False, 1.35, .32)]


if EINST == 0:                             # Auswurf am Nest: feine, gleichmäßige, trockene Erde
    SAND = [(n, k, e, l, w) for (n, k, e, l, _), w in zip(SAND, (.018, .037, .025, .58, .34))]
KOERNER = []


class Decke:
    """Oberkante aus Boden und Körnern: darauf laufen die Tiere, sonst stecken die kleinen bis zum Rücken im Sand"""
    def __init__(s, d=.02):
        from scipy.ndimage import gaussian_filter, maximum_filter
        k = np.concatenate(KOERNER) if KOERNER else np.zeros((0, 4))
        s.d, s.x0, s.z0 = d, *((k[:, :2].min(0) - 1) if len(k) else (0, 0))
        nx, nz = (np.ceil((k[:, :2].max(0) + 1 - [s.x0, s.z0]) / d).astype(int) if len(k) else (4, 4))
        X, Z = s.x0 + np.arange(nx) * d, s.z0 + np.arange(nz) * d
        h = np.concatenate([hoch(*np.meshgrid(X, z)) for z in np.array_split(Z, max(1, nz // 200))])
        k = k[k[:, 3] < .12]                                   # über Steine wird nicht gestiegen, die liegen selten im Weg
        i, j = ((k[:, 0] - s.x0) / d).round().astype(int), ((k[:, 1] - s.z0) / d).round().astype(int)
        for di in range(-2, 3):
            for dj in range(-2, 3):
                q = (np.hypot(di, dj) * d) / (k[:, 3] * .5); w = q < 1
                np.maximum.at(h, (j[w] + dj, i[w] + di), k[w, 2] + .42 * k[w, 3] * np.sqrt(1 - q[w] ** 2))
        s.fuss = gaussian_filter(h, 1.0).astype(np.float32)
        s.leib = gaussian_filter(maximum_filter(h, 5), 3).astype(np.float32)

    def __call__(s, h, x, z):
        u, v = (np.asarray(x) - s.x0) / s.d, (np.asarray(z) - s.z0) / s.d
        aus = (u < 0) | (v < 0) | (u > h.shape[1] - 2) | (v > h.shape[0] - 2)
        u, v = np.clip(u, 0, h.shape[1] - 2), np.clip(v, 0, h.shape[0] - 2)
        i, j = u.astype(int), v.astype(int); a, b = u - i, v - j
        r = (h[j, i] * (1 - a) + h[j, i + 1] * a) * (1 - b) + (h[j + 1, i] * (1 - a) + h[j + 1, i + 1] * a) * b
        return np.where(aus, hoch(x, z), r)


def sand(mitte, radius, zahl, g0, g1, saat, dichte=None, tief=.30):
    """Körner rund um mitte (Blender x, y), Größen g0..g1 (viele kleine, wenige große)"""
    r = np.random.default_rng(saat)
    q = r.random((zahl, 2)); a = q[:, 0] * 2 * np.pi; d = radius * np.sqrt(q[:, 1])
    x, y = mitte[0] + d * np.cos(a), mitte[1] + d * np.sin(a)
    if dichte is not None:
        k = r.random(zahl) < dichte(x, y); x, y = x[k], y[k]
    g_ = g0 * (g1 / g0) ** (r.random(len(x)) ** 2.2)
    p = np.stack([x, y, hoch(x, y) + g_ * (.5 - tief) * .75], 1)
    dq, da = am_glas(x, y); da = da & (g_ < .12)                            # das Glas drückt die Krumen unter sich in die Erde
    p[:, 2] = np.where(da & (dq < .86), np.minimum(p[:, 2], _ta[1] - np.sqrt(np.maximum(.86 ** 2 - dq * dq, 0)) - g_ * .42), p[:, 2])
    k = im_blick(p, g_) & ~(am_glas(x, y)[1] & (np.hypot(dq, p[:, 2] - _ta[1]) < .855 + g_ * .40)); p, g_ = p[k], g_[k]
    KOERNER.append(np.column_stack([p, g_]))
    art = r.choice(len(SAND), len(p), p=[s[4] for s in SAND])
    for i, (name, kw, eck, lang, _) in enumerate(SAND):
        w = r.integers(0, 3, len(p))
        for v in range(3):
            j = (art == i) & (w == v)
            if j.sum():
                if kw is None:
                    mat = bpy.data.materials.get(name) or natur.krume_mat(name, (1.0 if name == "erde1" else .72) * (1.55 if EINST == 0 else 1.2))
                    fo = natur.krume_form(saat * 31 + i * 7 + v, 6 if g1 > .1 else 5, lang); fo.data.materials.append(mat)
                    streuen(fo, p[j], g_[j], saat=saat + i * 5 + v)
                    continue
                mat = bpy.data.materials.get(name) or korn_mat(name, **kw)
                streuen(korn_form(saat * 31 + i * 7 + v, eck, lang, mat), p[j], g_[j], saat=saat + i * 5 + v)
    return len(p)


def fasern(mitte, radius, zahl, saat):
    """Würzelchen, Pflanzenfasern, Halmstückchen, die herumliegen"""
    r = np.random.default_rng(saat)
    a = r.random(zahl) * 2 * np.pi; d = radius * np.sqrt(r.random(zahl))
    x, y = mitte[0] + d * np.cos(a), mitte[1] + d * np.sin(a)
    k = im_blick(np.stack([x, y, hoch(x, y)], 1), .5) & ~(am_glas(x, y)[1] & (am_glas(x, y)[0] < 1.5)); x, y = x[k], y[k]; n = len(x)
    if not n:
        return
    L = .25 * (6.0 ** (r.random(n) ** 1.8)); w = r.random(n) * 2 * np.pi; kr = r.normal(0, .55, n); m_ = 9
    P = np.empty((n, m_, 3), np.float32)
    for j in range(m_):
        P[:, j, 0], P[:, j, 1] = x, y
        P[:, j, 2] = hoch(x, y) + .012 + .05 * np.sin(j / (m_ - 1) * np.pi) * r.random(n)
        x = x + np.cos(w) * L / m_; y = y + np.sin(w) * L / m_; w = w + kr / m_ + r.normal(0, .12, n)
    dick = .0011 * (4.5 ** r.random(n))
    W = np.repeat(dick[:, None], m_, 1) * np.linspace(1, .55, m_)
    cu = bpy.data.hair_curves.new("fasern"); cu.add_curves([m_] * n)
    cu.points.foreach_set("position", P.ravel())
    at = cu.attributes.get("radius") or cu.attributes.new("radius", "FLOAT", "POINT"); at.data.foreach_set("value", W.astype(np.float32).ravel())
    m = Mat("faser")
    hi = m.n("ShaderNodeHairInfo").outputs["Random"]
    m.l(m.ramp(hi, [(0, (.10, .06, .03)), (.4, (.27, .17, .08)), (.75, (.45, .33, .17)), (1, (.60, .48, .28))]), m.b.inputs["Base Color"]); m.b.inputs["Roughness"].default_value = .7
    cu.materials.append(m.m)
    o = bpy.data.objects.new("fasern", cu); sc.collection.objects.link(o)


# ------------------------------------------------------------------ Pflanzen des Films (Lage aus introlab), Materialien neu
def blatt_mat(key):
    m = Mat(key)
    ordner = "Wiese" if key in ("gras", "loewenzahn", "kraut") else "Deko"
    p = os.path.join(ROH, ordner, "T_Deko_" + key + "_")
    col = tex(m, p + "farbe.jpg", False, None).outputs[0]
    zu = m.n("ShaderNodeObjectInfo").outputs["Random"]
    hs = m.n("ShaderNodeHueSaturation"); m.l(col, hs.inputs["Color"])
    m.l(m.math("ADD", .485, m.math("MULTIPLY", zu, .03)), hs.inputs["Hue"]); hs.inputs["Saturation"].default_value = .82
    m.l(m.math("ADD", .75, m.math("MULTIPLY", m.math("FRACT", m.math("MULTIPLY", zu, 7.3)), .5)), hs.inputs["Value"])
    col = hs.outputs[0]
    if key == "moos":
        col = m.mix(1, col, m.n("ShaderNodeVertexColor").outputs[0], "MULTIPLY")
    tint = {"gras": (1, .97, .82), "moos": (.8, .95, .45), "zweig": (.7, .6, .5), "laub": (.75, .62, .52)}.get(key, (1, 1, 1))
    col = m.mix(1, col, tint, "MULTIPLY")
    m.l(col, m.b.inputs["Base Color"])
    ma = m.n("ShaderNodeSeparateColor"); m.l(tex(m, p + "maske.jpg", True, None).outputs[0], ma.inputs[0])
    m.l(m.math("ADD", .28, m.math("MULTIPLY", ma.outputs[1], .62)), m.b.inputs["Roughness"])
    nm = m.n("ShaderNodeNormalMap"); m.l(tex(m, p + "normal.jpg", True, None).outputs[0], nm.inputs[1]); nm.inputs[0].default_value = 1.3
    m.l(nm.outputs[0], m.b.inputs["Normal"])
    m.b.inputs["Specular IOR Level"].default_value = .22
    if key in ("rinde", "zweig"):
        return m.m
    tr, mx, tp, cut = m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader"), m.n("ShaderNodeBsdfTransparent"), m.n("ShaderNodeMixShader")
    m.l(m.mix(1, col, (1.25, 1.35, .5) if key != "laub" else (1.3, 1.0, .6), "MULTIPLY"), tr.inputs[0])
    mx.inputs[0].default_value = .45 if key != "laub" else .3
    m.l(m.b.outputs[0], mx.inputs[1]); m.l(tr.outputs[0], mx.inputs[2])
    m.l(m.math("GREATER_THAN", ma.outputs[2], .4), cut.inputs[0]); m.l(tp.outputs[0], cut.inputs[1]); m.l(mx.outputs[0], cut.inputs[2]); m.l(cut.outputs[0], m.out.inputs[0])
    return m.m


def stein_mat(name, foto, tile, farbe, rau):
    m = Mat(name)
    tc = m.n("ShaderNodeNewGeometry").outputs["Position"]
    lum = None
    for t in (tile, tile / 4.3):
        v = m.n("ShaderNodeVectorMath", operation="SCALE"); m.l(tc, v.inputs[0]); v.inputs["Scale"].default_value = 1 / t
        x = tex(m, os.path.join(ROH, "Deko", foto + "_farbe.jpg"), False, v.outputs[0]); x.projection, x.projection_blend = "BOX", .3
        q = m.mix(1, x.outputs[0], (2.857, 2.857, 2.857), "MULTIPLY")
        lum = q if lum is None else m.mix(1, lum, q, "MULTIPLY")
    zu = m.n("ShaderNodeObjectInfo").outputs["Random"]
    f = m.ramp(zu, [(0, farbe), (.5, tuple(x * .6 for x in farbe)), (1, (farbe[0] * 1.3, farbe[1] * 1.1, farbe[2] * .85))])
    m.l(m.mix(1, lum, f, "MULTIPLY"), m.b.inputs["Base Color"]); m.b.inputs["Roughness"].default_value = rau
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .8; bu.inputs["Distance"].default_value = .03
    m.l(lum, bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


def stoert(p, breit, hoch_):
    """steht etwas mit Breite breit und Höhe hoch_ (cm) zwischen Kamera und Hauptdarstellerin? Am Bildrand darf Unscharfes stehen"""
    p = np.atleast_2d(p); weg = np.zeros(len(p), bool); breit, hoch_ = np.broadcast_to(breit, len(p)), np.broadcast_to(hoch_, len(p))
    for i in range(0, len(CP), max(1, len(CP) // 40)):
        d = CD[i][:2] / np.linalg.norm(CD[i][:2]); v = p[:, :2] - CP[i][:2]
        a = v @ d; q = np.abs(v[:, 0] * d[1] - v[:, 1] * d[0]); L = FOK[i] * np.linalg.norm(CD[i][:2])
        z = CP[i][2] + (FP[i][2] - CP[i][2]) * np.clip(a / L, 0, 1)
        weg |= (a > -.8) & (a < L + 1.2) & (q < np.maximum(a, .4) * math.tan(FOV * .36) + breit) & (p[:, 2] + hoch_ > z - .22 - .05 * np.maximum(a, 0))
    return weg


def verdeckt(me, M, _v={}):
    """liegt etwas von diesem Ding irgendwann vor der Bildmitte? Punkte des Netzes in die Kamera gerechnet"""
    if me.name not in _v:
        c = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c); c = c.reshape(-1, 3)
        _v[me.name] = c[::max(1, len(c) // 500)]
    p = _v[me.name] @ np.array(M.to_3x3()).T + np.array(M.translation); z = 0
    for i in range(0, len(CP), max(1, len(CP) // 16)):
        d = CD[i]; q = np.cross(d, [0, 0, 1]); q /= np.linalg.norm(q); h = np.cross(q, d); v = p - CP[i]
        a = v @ d; k = math.tan(FOV / 2)
        w = (a > .1) & (a < FOK[i] + .15) & (np.abs(v @ q) < a * k * .80 + .1) & (np.abs(v @ h) < a * k * .5 + .05)
        z = max(z, w.mean())
    return z > .004


def scans():
    gm = natur.scan_mat("grass_medium_02", .12)
    return dict(gras=natur.lade("grass_medium_02", list("abcde"), gm),
                loewenzahn=natur.lade("dandelion_01", [x + "_LOD0" for x in "abcde"], natur.scan_mat("dandelion_01", 0, .35)),
                kraut=natur.lade("weed_plant_02", [x + "_LOD0" for x in "abcde"], natur.scan_mat("weed_plant_02", 0, .35)) + natur.lade("nettle_plant", ["small_a_LOD0", "medium_a_LOD0", "medium_b_LOD0"], natur.scan_mat("nettle_plant", .3, .38)))


def streugut(mitte, radius, saat, menge=1.0, frei=lambda x, y: np.ones(len(x), bool)):
    """was auf einer Wiese liegt: verwelkte Halmstücke, Blattfetzen, Rinde, dazu Moospolster und kleine Gräser"""
    r = np.random.default_rng(saat)

    def orte(n, rad, abstand):
        a, d = r.random(n) * 2 * np.pi, rad * np.sqrt(r.random(n)); x, y = mitte[0] + d * np.cos(a), mitte[1] + d * np.sin(a)
        dq, da = am_glas(x, y); k = ~(da & (dq < .9 + abstand)) & frei(x, y); x, y = x[k], y[k]
        p = np.stack([x, y, hoch(x, y)], 1); return p[im_blick(p, .6)]

    def lege(me, p, M, pruef=True):
        W = Matrix.Translation(p) @ M
        if pruef and verdeckt(me, W):
            return
        o = bpy.data.objects.new("streugut", me); sc.collection.objects.link(o); o.matrix_world = W

    # Moos in Polstern
    mm = natur.scan_mat("moss_01", 0, .30, .66, .62, (.88, 1.0, .52))
    moos = natur.lade("moss_01", [x + "_LOD0" for x in "abcdefgh"], mm, 0)
    for c in orte(int(26 * menge), radius, .5):
        R = r.uniform(.5, 1.7); n = int(150 * R * R); a, d = r.random(n) * 6.283, R * np.sqrt(r.random(n)) * (1 + .3 * np.sin(3 * r.random(n)))
        x, y = c[0] + d * np.cos(a), c[1] + d * np.sin(a); k = frei(x, y) & ~(am_glas(x, y)[1] & (am_glas(x, y)[0] < .95)); x, y, d = x[k], y[k], d[k]
        k = ~stoert(np.stack([x, y, hoch(x, y)], 1), .15, .55); x, y, d = x[k], y[k], d[k]
        z = hoch(x, y) + .16 * np.maximum(1 - (d / R) ** 2, 0) * R - .10
        for i in range(len(x)):
            me, g = moos[r.integers(len(moos))]; t = r.normal(0, .28, 2)
            lege(me, (x[i], y[i], z[i]), Matrix.Rotation(r.random() * 6.283, 4, "Z") @ Matrix.Rotation(t[0], 4, "X") @ Matrix.Rotation(t[1], 4, "Y") @ Matrix.Scale(r.uniform(.45, .85) / g * (1.15 - .5 * d[i] / R), 4))
    # verwelkte Halme, flach hingeworfen
    alt = natur.lade("grass_medium_02", list("abd"), natur.scan_mat("grass_medium_02", 1.25, .25, .75, .95, (1.1, 1.0, .7)))
    for p in orte(int(70 * menge), radius, .2):
        me, g = alt[r.integers(len(alt))]; h_ = r.uniform(1.6, 4.2); f = h_ / g
        lege(me, p + [0, 0, .06], Matrix.Rotation(r.random() * 6.283, 4, "Z") @ Matrix.Rotation(r.uniform(1.25, 1.52), 4, "X") @ Matrix.Diagonal((f * 1.2, f, f * .35, 1)))
    # Blattfetzen
    bl = natur.lade("weed_plant_02", ["a_LOD0", "b_LOD0", "d_LOD0"], natur.scan_mat("weed_plant_02", 0, .2, .35, .55, (1.2, .9, .5)), 0)
    # Rinde und Holzstückchen
    ri = natur.lade("bark_debris_01", [x + "_LOD0" for x in "abcd"], natur.scan_mat("bark_debris_01", 0, 0, .7, .75), 0)
    stuecke = []
    for me, g in ri:
        stuecke += teile(me, 60)
    for p in orte(int(420 * menge), radius, .3):
        me, g = stuecke[r.integers(len(stuecke))]
        lege(me, p + [0, 0, .015], Matrix.Rotation(r.random() * 6.283, 4, "Z") @ Matrix.Rotation(r.normal(0, .35), 4, "X") @ Matrix.Scale(.06 * 9 ** (r.random() ** 1.8) / g, 4))
    # junge Gräser zwischendurch
    jung = natur.lade("grass_medium_02", list("abc"), natur.scan_mat("grass_medium_02", .2, .45, 1.0, 1.1))
    for p in orte(int(24 * menge), radius, .9):
        me, g = jung[r.integers(len(jung))]; h_ = r.uniform(2.0, 5.5)
        lege(me, p - [0, 0, .05], Matrix.Rotation(r.random() * 6.283, 4, "Z") @ Matrix.Scale(h_ / g, 4))


def teile(me, hoechstens):
    """zerlegt einen Scan in seine einzelnen losen Stücke: [(Mesh um den Mittelpunkt, Größe)]"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    n = len(me.vertices); e = np.empty(len(me.edges) * 2, np.int32); me.edges.foreach_get("vertices", e); e = e.reshape(-1, 2)
    zahl, L = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)), directed=False)
    c = np.empty(n * 3, np.float32); me.vertices.foreach_get("co", c); c = c.reshape(-1, 3)
    li = np.empty(len(me.loops), np.int32); me.loops.foreach_get("vertex_index", li)
    ps = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get("loop_start", ps); pt = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get("loop_total", pt)
    uv = np.empty(len(me.loops) * 2, np.float32); me.uv_layers.active.data.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
    fl = L[li[ps]]; r = []
    for q in np.argsort(-np.bincount(fl, minlength=zahl))[:hoechstens]:
        j = np.nonzero(fl == q)[0]
        if len(j) < 40:
            break
        lo = np.concatenate([np.arange(ps[x], ps[x] + pt[x]) for x in j]); v, inv = np.unique(li[lo], return_inverse=True)
        w = c[v] - c[v].mean(0); m = bpy.data.meshes.new("stueck")
        m.vertices.add(len(v)); m.vertices.foreach_set("co", w.ravel()); m.loops.add(len(lo)); m.loops.foreach_set("vertex_index", inv.astype(np.int32))
        m.polygons.add(len(j)); m.polygons.foreach_set("loop_start", np.r_[0, np.cumsum(pt[j])[:-1]].astype(np.int32)); m.polygons.foreach_set("use_smooth", np.ones(len(j), bool))
        m.uv_layers.new(name="UVMap").data.foreach_set("uv", uv[lo].ravel()); m.update(calc_edges=True); m.materials.append(me.materials[0])
        r.append((m, float(np.ptp(w, axis=0).max())))
    return r


def pflanzen():
    info = json.load(open(os.path.join(ROH, "Wiese", "wiese.json"))); info.update(json.load(open(os.path.join(ROH, "Deko", "deko.json"))))
    fix = Matrix(((0, -1, 0, 0), (1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))) @ Matrix.Scale(100, 4)
    MA, forms, gross, art = {}, [], [], []
    SC = scans()
    for name in S["meshes"]:
        folder = "Wiese" if os.path.exists(os.path.join(ROH, "Wiese", name + ".glb")) else "Deko"
        vor = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(ROH, folder, name + ".glb"))
        o = next(x for x in bpy.data.objects if x not in vor and x.type == "MESH"); me = o.data
        me.transform(fix @ o.matrix_world); me.materials.clear()
        k = info[name]["textur"]
        if k in ("gras", "loewenzahn", "kraut"):
            for x in [x for x in bpy.data.objects if x not in vor]:
                bpy.data.objects.remove(x)
            c = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c)
            forms.append(None); gross.append(float(np.abs(c).max())); art.append(k); continue
        art.append(k)
        if k not in MA:
            MA[k] = stein_mat(k, *{"steine": ("T_Stein_hell", 2.6, (.30, .235, .165), .7), "felsen": ("T_Stein_grau", 2.6, (.24, .21, .18), .7), "krume": ("T_Erde", 1.6, (.16, .10, .06), .95)}[k]) if k in ("steine", "felsen", "krume") else blatt_mat(k)
        me.materials.append(MA[k])
        for x in [x for x in bpy.data.objects if x not in vor]:
            bpy.data.objects.remove(x)
        c = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c)
        forms.append(me); gross.append(float(np.abs(c).max()))
    I = np.array(S["inst"]); P = B(I[:, 1:4]); k = I[:, 0].astype(int); r = np.array(gross)[k] * I[:, 8]
    P[:, 2] += relief(P[:, 0], P[:, 1]) * .8
    namen = np.array(S["meshes"])[k]
    weg = np.array([n.startswith(("SM_Krume", "SM_Kies_")) for n in namen]) & (r < .5)          # die kleinen Steinchen macht sand()
    nah = r > 3 if EINST in (2,) else r > 0
    dq, da = am_glas(P[:, 0], P[:, 1]); weg |= da & (dq < .8 + np.minimum(r, .8))
    for i in np.nonzero(im_blick(P, r) & ~weg & nah)[0]:
        up = Vector((I[i, 4], I[i, 6], I[i, 5])).normalized()
        if forms[k[i]] is None:
            L = SC[art[k[i]]]; g = np.array([x[1] for x in L]); zu = np.random.default_rng(i)
            me, gr = L[int(zu.choice(len(L)))] if art[k[i]] != "gras" else L[int(np.argmin(np.abs(np.log(g * .40 / max(r[i], .5))) + zu.random(len(L)) * .5))]
            f = r[i] * 1.05 / gr
            f = np.clip(f, .16, .62) if art[k[i]] == "gras" else f
            W = Matrix.Translation(P[i] - np.array([0, 0, .05])) @ Vector((0, 0, 1)).rotation_difference(up).to_matrix().to_4x4() @ Matrix.Rotation(I[i, 7], 4, "Z") @ Matrix.Scale(f, 4)
            if not verdeckt(me, W):
                o = bpy.data.objects.new(namen[i], me); sc.collection.objects.link(o); o.matrix_world = W
            continue
        o = bpy.data.objects.new(namen[i], forms[k[i]]); sc.collection.objects.link(o)
        o.matrix_world = Matrix.Translation(P[i]) @ Vector((0, 0, 1)).rotation_difference(up).to_matrix().to_4x4() @ Matrix.Rotation(I[i, 7], 4, "Z") @ Matrix.Scale(I[i, 8], 4)


def am_halm():
    """Verlauf des Halms (Spiel-Achsen): Mitte je Reihe, Halbmesser, Querrichtung und Blattnormale (zur Königin hin). Im Spiel ein runder Stängel, im Film ein Blatt"""
    b = open(os.path.join(OUT, "halm.bin"), "rb").read(); nv = int(np.frombuffer(b, np.int32, 2)[0])
    v = np.frombuffer(b, np.float32, nv * 3, 8).reshape(-1, 15, 3).astype(float); c = v[:, :14].mean(1); t = nrm(np.gradient(c, axis=0))
    u = np.linspace(0, 1, len(c)); h_ = u * 1.13; y0 = c[0, 1]                   # etwas länger als im Spiel, damit sie nicht über der Blattspitze sitzt
    c = np.stack([4.6 + .5 * h_ + 1.7 * h_ ** 3, y0 + 8.6 * (h_ - .1 * h_ ** 2), 2.4 + .5 * h_ ** 2], 1); t = nrm(np.gradient(c, axis=0)); d0 = v - v[:, :14].mean(1)[:, None]; v = c[:, None] + d0
    ra = (.315 - .085 * u) * np.sqrt(np.clip((1.004 - u) / .10, 0, 1))         # halbe Blattbreite in cm, zur Spitze hin schmal
    V = np.array([k["tiere"]["1"][8:23] for k in K if "1" in k["tiere"] and k["tiere"]["1"][2] < .5]).reshape(-1, 5, 3)
    V = V[(V[:, 3, 1] < .5) & (V[:, 1, 1] > 2)] if EINST == 1 else V[:0]; V = V[np.argsort(V[:, 1, 1])]          # nur wenn sie am Halm sitzt, nach Höhe
    if not len(V):
        V = np.array([[[0, 0, 0], [0, 5, 0], [0, 0, 0], [-.30, .20, -.93], [0, 0, 0]]], float)
    auf = np.stack([np.interp(c[:, 1], V[:, 1, 1], V[:, 3, i]) for i in range(3)], 1)
    from scipy.ndimage import gaussian_filter1d
    auf = gaussian_filter1d(auf, 5, axis=0, mode="nearest"); auf = nrm(auf - t * dot(auf, t))
    return v, c, ra, np.cross(t, auf), auf


def halm():
    b = open(os.path.join(OUT, "halm.bin"), "rb").read(); nv, ni = np.frombuffer(b, np.int32, 2); o = 8; q = []
    for k in (3, 3, 2, 4):
        q.append(np.frombuffer(b, np.float32, nv * k, o).reshape(-1, k)); o += nv * k * 4
    f = np.frombuffer(b, np.int32, ni, o).reshape(-1, 3)
    v, c, ra, qu, au = am_halm(); d = v - c[:, None]; a_ = np.arctan2((d * au[:, None]).sum(2), (d * qu[:, None]).sum(2)); r_ = ra[:, None]
    v = c[:, None] + qu[:, None] * (np.cos(a_) * r_)[..., None] + au[:, None] * (.040 + r_ * .16 * np.cos(a_) ** 2)[..., None]      # flaches Blatt mit leichter Rinne
    n_ = nrm(qu[:, None] * (np.cos(a_) * .25 - .45 * np.cos(a_) * np.sin(a_))[..., None] + au[:, None] * np.sin(a_)[..., None])
    f = f[(np.sin(a_).ravel()[f] > -.05).all(1)][:, ::-1]                # nur die Oberseite, Umlauf nach außen: ein dünnes Blatt, durch das die Sonne scheint
    q[0], q[1] = v.reshape(-1, 3).astype(np.float32), n_.reshape(-1, 3).astype(np.float32)
    m = Mat("halm")
    me = tier.netz("halm", q[0], f, q[1], mats=[m.m])
    uv = me.uv_layers.new(name="UVMap"); uv.data.foreach_set("uv", q[2][f[:, ::-1].ravel()].ravel())
    u = m.n("ShaderNodeUVMap").outputs[0]; se = m.n("ShaderNodeSeparateXYZ"); m.l(u, se.inputs[0])
    mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (26, 1.2, 1); m.l(u, mp.inputs[0])
    ri = m.noise(mp.outputs[0], 1.0, 4, .6)
    pos = m.n("ShaderNodeNewGeometry").outputs["Position"]
    fl = m.noise(pos, 3.5, 5, .65)
    c = m.ramp(ri, [(.3, (.046, .070, .022)), (.5, (.088, .120, .040)), (.7, (.180, .205, .085))])
    c = m.mix(m.math("MULTIPLY", m.math("SUBTRACT", fl, .56, clamp=True), 2.6, clamp=True), c, (.30, .22, .09))
    m.l(c, m.b.inputs["Base Color"]); m.b.inputs["Roughness"].default_value = .42
    tl = m.n("ShaderNodeBsdfTranslucent"); m.l(m.mix(.6, c, (.17, .24, .040)), tl.inputs[0]); mx = m.n("ShaderNodeMixShader"); mx.inputs[0].default_value = .38
    m.l(m.b.outputs[0], mx.inputs[1]); m.l(tl.outputs[0], mx.inputs[2]); m.l(mx.outputs[0], m.out.inputs[0])
    m.b.inputs["Subsurface Weight"].default_value = .35; m.b.inputs["Subsurface Radius"].default_value = (.6, 1, .2); m.b.inputs["Subsurface Scale"].default_value = .05
    wv = m.math("SINE", m.math("MULTIPLY", m.math("ADD", se.outputs[0], m.math("MULTIPLY", m.noise(mp.outputs[0], .55, 2, .5), .020)), 2 * math.pi * 31))
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .7; bu.inputs["Distance"].default_value = .0055
    m.l(m.math("ADD", m.math("MULTIPLY", wv, m.math("ADD", .25, ri)), m.math("ADD", m.math("MULTIPLY", ri, 1.2), m.math("MULTIPLY", m.noise(pos, 90, 4, .7), .9))), bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    ob = bpy.data.objects.new("halm", me); sc.collection.objects.link(ob)
    # feine Härchen am Halm
    n = A.Netz(); n.add(q[0], q[1], f, (0, 0, 0, 0)); n.fertig()
    n.haare(5200, .024, .8, .00036, richtung=(0, 1, 0), saat=7, streu=.8); n.haare(1500, .040, .9, .00034, richtung=(0, 1, 0), saat=8, streu=.7)
    h, w = np.concatenate([q_[0] for q_ in n.haar]), np.concatenate([q_[1] for q_ in n.haar])
    hm = tier.haar_mat("halmhaar", (.36, .42, .22))
    o2 = bpy.data.objects.new("halmhaar", tier.fell("halmhaar", h, w, hm)); sc.collection.objects.link(o2)


# ------------------------------------------------------------------ echtes Glas
def dreh_mesh(name, prof_, seg, mat):
    """Drehkörper um x: prof_ = Liste (x, r); glatt"""
    P = np.array(prof_, float); a = np.linspace(0, 2 * np.pi, seg, endpoint=False)
    v = np.stack([np.repeat(P[:, 0], seg), np.outer(P[:, 1], np.cos(a)).ravel(), np.outer(P[:, 1], np.sin(a)).ravel()], 1)
    n = len(P); i, k = np.meshgrid(np.arange(n - 1), np.arange(seg), indexing="ij"); p = i * seg + k; q = i * seg + (k + 1) % seg
    f = np.stack([p, p + seg, q + seg, q], -1).reshape(-1, 4)
    w = v[f[:, [0, 1, 2]]]; w2 = v[f[:, [0, 2, 3]]]                     # Rauminhalt mit Vorzeichen: Normalen müssen aus dem Körper zeigen
    if np.einsum("ij,ij->i", w[:, 0], np.cross(w[:, 1], w[:, 2])).sum() + np.einsum("ij,ij->i", w2[:, 0], np.cross(w2[:, 1], w2[:, 2])).sum() < 0:
        f = f[:, ::-1]
    me = bpy.data.meshes.new(name); me.from_pydata(v.tolist(), [], f.tolist()); me.materials.append(mat)
    for x in me.polygons:
        x.use_smooth = True
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o)
    return o


def reagenzglas():
    T = S["tube"]; Ax = Bv(T[3:6]).normalized(); sd = Vector((0, 0, 1)).cross(Ax).normalized()
    mund = np.array(T[:3]) + np.array(T[3:6]) * 14
    base = Matrix.Translation(Bv(T[:3]) + Vector((0, 0, .0))) @ Matrix((Ax, sd, Ax.cross(sd))).transposed().to_4x4()
    m = Mat("glas"); m.b.inputs["Base Color"].default_value = (.975, .99, .98, 1); m.b.inputs["Transmission Weight"].default_value = 1; m.b.inputs["Roughness"].default_value = .0; m.b.inputs["IOR"].default_value = 1.45
    # Schatten: Licht geht fast ungehindert durch (Cycles rechnet sonst schwarze Glasschatten)
    lp = m.n("ShaderNodeLightPath"); tp = m.n("ShaderNodeBsdfTransparent"); mx = m.n("ShaderNodeMixShader"); lw = m.n("ShaderNodeLayerWeight"); lw.inputs[0].default_value = .25
    c = m.ramp(lw.outputs["Facing"], [(0, (.93, .95, .94)), (.7, (.75, .79, .77)), (1, (.25, .28, .27))]); m.l(c, tp.inputs[0])
    m.l(m.math("MAXIMUM", lp.outputs["Is Shadow Ray"], lp.outputs["Is Diffuse Ray"]), mx.inputs[0]); # Brechung und Spiegelung getrennt: unten spiegelt das Glas bei flachem Blick sonst Gras und Himmel wie eine trübe Pfütze
    so_ = m.n("ShaderNodeSeparateXYZ"); m.l(m.n("ShaderNodeTexCoord").outputs["Object"], so_.inputs[0]); rf, gl_, fr, gm_ = m.n("ShaderNodeBsdfRefraction"), m.n("ShaderNodeBsdfAnisotropic"), m.n("ShaderNodeFresnel"), m.n("ShaderNodeMixShader")
    rf.inputs["IOR"].default_value = float(os.environ.get("GLASIOR", 1.2)); m.l(m.math("ADD", 1.0006, m.math("MULTIPLY", m.math("MULTIPLY", m.math("ADD", so_.outputs[2], .45), 3, clamp=True), .199)), rf.inputs["IOR"]); rf.inputs["Roughness"].default_value = gl_.inputs["Roughness"].default_value = 0; rf.inputs["Color"].default_value = (.985, .995, .99, 1); fr.inputs["IOR"].default_value = 1.45
    aus_ = m.math("SUBTRACT", 1, m.n("ShaderNodeNewGeometry").outputs["Backfacing"])          # von innen keine Spiegelung, der Strahl bliebe sonst im Glas gefangen (schwarze Balken)
    m.l(m.math("MULTIPLY", m.math("MULTIPLY", fr.outputs[0], aus_), m.math("ADD", float(os.environ.get("BODENGLANZ", .12)), m.math("MULTIPLY", m.math("ADD", so_.outputs[2], .25), 2.2, clamp=True), clamp=True)), gm_.inputs[0]); m.l(rf.outputs[0], gm_.inputs[1]); m.l(gl_.outputs[0], gm_.inputs[2])
    # Totalreflexion im Glas gäbe schwarze Kanten: dort geht der Strahl gerade durch
    fg_, td, ed = m.n("ShaderNodeFresnel"), m.n("ShaderNodeBsdfTransparent"), m.n("ShaderNodeMixShader"); m.l(rf.inputs["IOR"].links[0].from_socket, fg_.inputs["IOR"]); td.inputs[0].default_value = (.93, .96, .945, 1)
    m.l(m.math("GREATER_THAN", fg_.outputs[0], .97), ed.inputs[0]); m.l(gm_.outputs[0], ed.inputs[1]); m.l(td.outputs[0], ed.inputs[2])
    rx = m.n("ShaderNodeMixShader"); m.l(m.math("GREATER_THAN", so_.outputs[0], 13.955), rx.inputs[0]); m.l(ed.outputs[0], rx.inputs[1]); m.l(m.b.outputs[0], rx.inputs[2])          # der runde Rand bricht wie echtes Glas: dunkle und helle Linien
    m.l(rx.outputs[0], mx.inputs[1]); m.l(tp.outputs[0], mx.inputs[2])
    # rundgeschmolzener Rand: sammelt Licht. Mit begrenzten Lichtwegen wäre er schwarz, darum heller Anteil
    se = m.n("ShaderNodeSeparateXYZ"); m.l(m.n("ShaderNodeTexCoord").outputs["Object"], se.inputs[0])
    am = m.math("MULTIPLY", m.math("SUBTRACT", se.outputs[0], 13.86), 9.0, clamp=True)
    gz, dz_, tz = m.n("ShaderNodeBsdfAnisotropic"), m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeBsdfTransparent")
    gz.inputs["Color"].default_value = (.95, .98, .97, 1); gz.inputs["Roughness"].default_value = .06; dz_.inputs[0].default_value = (.62, .72, .68, 1); tz.inputs[0].default_value = (.90, .95, .93, 1)
    r1, r2, r3 = m.n("ShaderNodeMixShader"), m.n("ShaderNodeMixShader"), m.n("ShaderNodeMixShader")
    r1.inputs[0].default_value = .22; m.l(tz.outputs[0], r1.inputs[1]); m.l(dz_.outputs[0], r1.inputs[2])
    m.l(m.math("ADD", .06, m.math("MULTIPLY", m.math("POWER", lw.outputs["Facing"], 2), .55)), r2.inputs[0]); m.l(r1.outputs[0], r2.inputs[1]); m.l(gz.outputs[0], r2.inputs[2])
    m.l(m.math("MULTIPLY", am, float(os.environ.get("RANDGLAS", .06))), r3.inputs[0]); m.l(mx.outputs[0], r3.inputs[1]); m.l(r2.outputs[0], r3.inputs[2]); m.l(r3.outputs[0], m.out.inputs[0])
    Ra, Ri, L = .85, .80, 14.0
    ku = lambda R, x0, s: [(x0 + R - R * math.cos(a), R * math.sin(a)) for a in np.linspace(.001, math.pi / 2, 26)]
    aussen = ku(Ra, 0, 1) + [(x, Ra) for x in np.linspace(1, L - .14, 40)] + [(L - .11, Ra), (L - .085, Ra)]
    rand = [(L - .07 + .07 * math.sin(a) * .9, Ra + .010 * math.sin(a * 2)) for a in np.linspace(.1, math.pi / 2, 10)] + [(L + .0, (Ra + Ri) / 2)]
    innen = [(L - .02, Ri + .010), (L - .06, Ri), (L - .08, Ri), (L - .12, Ri)] + [(x, Ri) for x in np.linspace(L - .5, 1, 40)] + [(.085 + x, r) for x, r in reversed(ku(Ri, 0, 1))]
    dreh_mesh("glas", aussen + rand + innen, 160, m.m).matrix_world = base
    w = Mat("wasser"); w.b.inputs["Transmission Weight"].default_value = 1; w.b.inputs["Roughness"].default_value = 0; w.b.inputs["IOR"].default_value = 1.33; w.b.inputs["Base Color"].default_value = (.96, .985, .99, 1)
    lp = w.n("ShaderNodeLightPath"); tp = w.n("ShaderNodeBsdfTransparent"); mx = w.n("ShaderNodeMixShader"); w.l(lp.outputs["Is Shadow Ray"], mx.inputs[0]); w.l(w.b.outputs[0], mx.inputs[1]); w.l(tp.outputs[0], mx.inputs[2]); w.l(mx.outputs[0], w.out.inputs[0])
    dreh_mesh("wasser", [(.10 + x, r) for x, r in ku(Ri - .006, 0, 1)] + [(x, Ri - .006) for x in np.linspace(1, 3.0, 12)] + [(2.96, .5), (2.92, .001)], 96, w.m).matrix_world = base
    # Watte: Kern + viele Fasern
    r = np.random.default_rng(3)
    wm = Mat("watte"); wm.b.inputs["Base Color"].default_value = (.90, .90, .885, 1); wm.b.inputs["Roughness"].default_value = 1; wm.b.inputs["Specular IOR Level"].default_value = 0
    tl_, mx_ = wm.n("ShaderNodeBsdfTranslucent"), wm.n("ShaderNodeMixShader"); tl_.inputs[0].default_value = (.92, .92, .91, 1); mx_.inputs[0].default_value = .5      # Licht geht durch die Fasern; Subsurface streut im Standard rot
    wz = wm.ramp(wm.n("ShaderNodeHairInfo").outputs["Random"], [(0, (.50, .49, .46)), (.35, (.72, .72, .70)), (1, (.88, .88, .86))]); wm.l(wz, wm.b.inputs["Base Color"]); wm.l(wz, tl_.inputs[0])          # Fasern verschieden hell: sonst ist die Watte im Schatten glatt wie Gips
    wm.l(wm.b.outputs[0], mx_.inputs[1]); wm.l(tl_.outputs[0], mx_.inputs[2]); wm.l(mx_.outputs[0], wm.out.inputs[0])
    dreh_mesh("wattekern", [(3.0, .001), (3.04, .5), (3.18, .55), (5.1, .58), (5.4, .57), (5.60, .54), (5.70, .42), (5.72, .001)], 60, wm.m).matrix_world = base
    n = 330000; a = r.random(n) * 2 * np.pi; rr = .74 * np.sqrt(r.random(n)); x = 5.34 + .52 * np.sqrt(np.clip(1 - (rr / .80) ** 2, 0, 1)) * r.uniform(.75, 1.02, n)
    k_ = r.random(n) < .79; x[k_] = 3.05 + 2.55 * r.random(k_.sum()) ** .9; rr[k_] = r.uniform(.56, .755, k_.sum())          # auch der Mantel des Pfropfens ist faserig
    x = x + .05 * np.sin(a * 3 + 1.1 + 5 * rr) * rr + .035 * np.sin(a * 7 + 9 * rr) * rr - .05 * r.random(n) ** 3          # ungleich gestopft
    p = np.stack([x, rr * np.cos(a), rr * np.sin(a)], 1); d = r.normal(size=(n, 3)) * [.45, 1, 1]; d[~k_, 0] *= .4; d = nrm(d)          # vorn liegen die Fasern an, der Rand ist rund: sonst steht dort eine Pelzkante
    ns_ = 3200; js = r.integers(0, ns_, n); bs = (r.random(n) < .72) & k_; ps = p[k_][r.integers(0, k_.sum(), ns_)]; ds = nrm(r.normal(size=(ns_, 3)) * [.8, 1, 1])          # gezupfte Strähnen statt gleichmäßigem Fell
    p[bs] = (ps[js] + ds[js] * r.normal(0, .10, (n, 1)) + r.normal(0, .016, (n, 3)))[bs]; d[bs] = nrm(ds[js] + r.normal(0, .22, (n, 3)))[bs]; Q = np.empty((n, 8, 3), np.float32)
    for j in range(8):
        Q[:, j] = p; d = nrm(d + r.normal(0, .30, (n, 3))); p = p + d * .072
        q_ = np.linalg.norm(p[:, 1:], axis=1, keepdims=True); p[:, 1:] *= np.minimum(1, .755 / q_)
    Q[~k_, :, 0] = Q[~k_, :1, 0] + (Q[~k_, :, 0] - Q[~k_, :1, 0]) * .28          # vorn liegen die Fasern flach und wirr, stehen sie ab, sieht es nach Kunstpelz aus
    al_ = np.arctan2(Q[..., 2], Q[..., 1]); lx_ = Q[..., 0]          # gestopfte Watte liegt in Falten, nur die Kuppen berühren das Glas
    falte = sum(np.sin(al_ * f_ + lx_ * h_ + p_) * g__ for f_, h_, p_, g__ in ((2, 5.1, .4, .30), (5, -8.3, 2.1, .28), (9, 13.0, 4.0, .24), (14, -21.0, 1.2, .18)))
    Q[..., 1:] *= (1 - .08 * np.clip(.30 - falte, 0, 1))[..., None]
    Q[..., 1:] *= np.minimum(1, .770 / np.maximum(np.linalg.norm(Q[..., 1:], axis=2, keepdims=True), 1e-6))          # keine Faser sticht durchs Glas
    cu = bpy.data.hair_curves.new("watte"); cu.add_curves([8] * n); cu.points.foreach_set("position", Q.ravel())
    at = cu.attributes.get("radius") or cu.attributes.new("radius", "FLOAT", "POINT"); at.data.foreach_set("value", np.repeat(.00032 * 2.8 ** r.random(n), 8).astype(np.float32)); cu.materials.append(wm.m)
    o = bpy.data.objects.new("watte", cu); sc.collection.objects.link(o); o.matrix_world = base
    # Sandbett auf dem Glasboden: darauf steht die Königin mit echtem Schatten, sonst schwebt sie über durchsichtigem Glas
    xx = np.linspace(5.5, 13.93, 900); q = np.linspace(-1, 1, 90); X_, Q_ = np.meshgrid(xx, q); br = np.sqrt(np.maximum((Ri - .004) ** 2 - bett(X_, 0) ** 2, 0)); Y_ = Q_ * br; H_ = np.maximum(bett(X_, Y_), -np.sqrt((Ri - .003) ** 2 - Y_ ** 2))
    v = np.stack([X_, Y_, H_], -1).reshape(-1, 3); m_ = len(xx); j, i = np.meshgrid(np.arange(len(q) - 1), np.arange(m_ - 1), indexing="ij"); p = (j * m_ + i).ravel()
    me = bpy.data.meshes.new("bett"); me.from_pydata(v.tolist(), [], np.stack([p, p + 1, p + m_ + 1, p + m_], 1).tolist()); st = Mat("bett"); tc = st.n("ShaderNodeTexCoord").outputs["Object"]
    st.l(st.ramp(st.noise(tc, 60, 5, .75), [(.3, (.075, .052, .032)), (.5, (.14, .100, .064)), (.7, (.26, .195, .130))]), st.b.inputs["Base Color"]); st.b.inputs["Roughness"].default_value = .9; st.b.inputs["Specular IOR Level"].default_value = .2
    bu = st.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .8; bu.inputs["Distance"].default_value = .012; st.l(st.noise(tc, 75, 5, .7), bu.inputs["Height"]); st.l(bu.outputs[0], st.b.inputs["Normal"])
    me.materials.append(st.m); o = bpy.data.objects.new("bett", me); sc.collection.objects.link(o); o.matrix_world = base
    # Unterseite des Betts liegt am Glas an: durch die Wand sieht man Sand statt eines schwarzen Hohlraums
    A0_ = np.arcsin(np.clip(br / Ri, 0, 1)) * 1.02; v = np.stack([X_, (Ri - .003) * np.sin(Q_ * A0_), -(Ri - .003) * np.cos(Q_ * A0_)], -1).reshape(-1, 3)
    m2 = bpy.data.meshes.new("bettrand"); m2.from_pydata(v.tolist(), [], np.stack([p, p + 1, p + m_ + 1, p + m_], 1).tolist()); m2.materials.append(st.m); o = bpy.data.objects.new("bettrand", m2); sc.collection.objects.link(o); o.matrix_world = base
    n = 26000; xx = r.uniform(5.6, 13.9, n); g_ = .013 * 3.4 ** (r.random(n) ** 2.4); br = np.sqrt(np.maximum(Ri ** 2 - bett(xx, 0) ** 2, 0)); yy = br * r.uniform(-1, 1, n); zz_ = bett(xx, yy) + g_ * .10
    k = np.hypot(yy, zz_) < Ri - g_ * .42; P_ = np.stack([xx, yy, zz_], 1)[k]; g_ = g_[k]; P_ = P_ @ np.array(base.to_3x3()).T + np.array(base.translation); w = r.choice(3, len(g_), p=(.36, .46, .18)); w2 = r.integers(0, 2, len(g_))
    for a_ in range(3):
        name, kw, eck, lang, _ = SAND[a_]; mat = bpy.data.materials.get(name) or korn_mat(name, **kw)
        for v_ in range(2):
            j = (w == a_) & (w2 == v_); streuen(korn_form(9100 + a_ * 7 + v_, eck, lang, mat), P_[j], g_[j], saat=9200 + a_ * 3 + v_)
    # am Glas haften Körnchen und Erdstaub, nach oben immer weniger: sonst liegt das Bett wie ein Brett im Rohr
    n = 16000; xx = r.uniform(5.6, 13.9, n); fl_ = .5 + .5 * np.sin(xx * 1.9 + 1) * np.sin(xx * 4.3); sd_ = r.choice([-1, 1], n); a = sd_ * (np.arcsin(np.clip(np.sqrt(np.maximum(Ri ** 2 - bett(xx, 0) ** 2, 0)) / Ri, 0, 1)) - .03 + r.exponential(.03 + .06 * fl_, n))
    g_ = .008 * 3.2 ** (r.random(n) ** 2.0) * np.exp(-.5 * np.abs(a)); q_ = Ri - .35 * g_; P_ = np.stack([xx, q_ * np.sin(a), -q_ * np.cos(a)], 1) @ np.array(base.to_3x3()).T + np.array(base.translation); w = r.integers(0, 4, n)
    for v_ in range(4):
        if v_ < 2:
            fo = natur.krume_form(9150 + v_, 4, 1.1); fo.data.materials.append(bpy.data.materials.get("erde1") or natur.krume_mat("erde1", 1.2))
        else:
            name, kw, eck, lang, _ = SAND[v_ - 2]; fo = korn_form(9150 + v_, eck, lang, bpy.data.materials.get(name) or korn_mat(name, **kw))
        streuen(fo, P_[w == v_], g_[w == v_], saat=9250 + v_)
    # Erde schmiegt sich von außen ans Rohr: sonst steht dort ein schwarzer Spalt
    n = 200000; xx = r.uniform(-.2, 14.0, n); q_ = r.choice([-1, 1], n) * r.uniform(.30, .855, n); g_ = .016 * 3.6 ** (r.random(n) ** 2.4)
    X3 = _ta[0] + xx * _tb[0] + q_ * _tb[2]; Z3 = _ta[2] + xx * _tb[2] - q_ * _tb[0]; ho_ = GRUND(X3, Z3) + relief(X3, Z3); mu_ = _ta[1] + xx * _tb[1] - np.sqrt(np.maximum((Ra + .004 + g_ * .42) ** 2 - q_ ** 2, 0))
    k = (ho_ + .24 > mu_) & (ho_ - .16 < mu_); P_ = np.stack([X3, Z3, np.where(mu_ > ho_, ho_ + (mu_ - ho_) * r.random(n) ** .4, mu_)], 1)[k]; g_ = g_[k]; w = r.integers(0, 3, len(g_)); print("Erde am Rohr", len(g_))
    for v_ in range(3):
        fo = natur.krume_form(9170 + v_, 5, 1.1); fo.data.materials.append(bpy.data.materials.get("erde1") or natur.krume_mat("erde1", 1.2)); streuen(fo, P_[w == v_], g_[w == v_], saat=9270 + v_)
    # hineingetragene Erdkrümel
    n = 900; xx = r.uniform(6.2, 13.6, n); g_ = .012 * 5.5 ** (r.random(n) ** 3.0); yy = r.uniform(-.38, .38, n); P_ = np.stack([xx, yy, bett(xx, yy) + g_ * .25], 1) @ np.array(base.to_3x3()).T + np.array(base.translation); w = r.integers(0, 3, n)
    for v_ in range(3):
        fo = natur.krume_form(9100 + v_, 5, 1.0 + .25 * v_); fo.data.materials.append(bpy.data.materials.get("erde1") or natur.krume_mat("erde1", 1.2)); streuen(fo, P_[w == v_], g_[w == v_], saat=9200 + v_)
    # heller Himmelsstreifen, nur in Spiegelungen: gibt dem Rohr seine durchgehenden Glanzkanten
    lm = Mat("streif"); em = lm.n("ShaderNodeEmission"); em.inputs[0].default_value = (1, .97, .92, 1); lx = lm.n("ShaderNodeSeparateXYZ"); lo_ = lm.n("ShaderNodeTexCoord").outputs["Object"]; lm.l(lo_, lx.inputs[0]); lg = lm.math("POWER", lm.math("SUBTRACT", 1, lm.math("ABSOLUTE", lx.outputs[1]), clamp=True), 2.6); lm.l(lm.math("MULTIPLY", lm.math("MULTIPLY", lg, float(os.environ.get("STREIF", 8))), lm.math("ADD", .06, lm.math("MULTIPLY", lm.math("SUBTRACT", lm.noise(lo_, .55, 4, .65), .44, clamp=True), 7))), em.inputs[1]); lm.l(em.outputs[0], lm.out.inputs[0])
    me = bpy.data.meshes.new("streif"); me.from_pydata([(-4, -1, 0), (22, -1, 0), (22, 1, 0), (-4, 1, 0)], [], [(0, 1, 2, 3)]); me.materials.append(lm.m)
    o = bpy.data.objects.new("streif", me); sc.collection.objects.link(o); o.matrix_world = base @ Matrix.Translation((0, -4.0, 9.0)) @ Matrix.Diagonal((1, 2.4, 1, 1))
    # zweiter Schein hinter der Kamera: zeichnet die vordere Rohrwand nach, sonst liest sich das Rohr als Erdrinne
    o2 = bpy.data.objects.new("streif2", me.copy()); m2 = lm.m.copy(); o2.data.materials.clear(); o2.data.materials.append(m2); sc.collection.objects.link(o2)
    next(q for q in m2.node_tree.nodes if q.type == "MATH" and abs(q.inputs[1].default_value - 8) < 1e-6 and not q.inputs[1].is_linked and q.operation == "MULTIPLY").inputs[1].default_value = float(os.environ.get("STREIF2", 12))
    o2.matrix_world = base @ Matrix.Translation((0, -9.0, float(os.environ.get("STREIFH", 4.6)))) @ Matrix.Rotation(math.radians(75), 4, "X") @ Matrix.Diagonal((1, 3.4, 1, 1))
    for o in (o, o2):
        o.visible_camera = o.visible_diffuse = o.visible_shadow = o.visible_transmission = o.visible_volume_scatter = False
    return base


# ------------------------------------------------------------------ Tiere
def weich(V, J, luft, zf):
    """Abheben und Aufsetzen: im Kern wechselt die Haltung von einem Bild zum nächsten. Der Sprung wird aufgefangen und klingt ab:
    zuerst lösen sich die Beine, dann drehen Kopf und Leib, zuletzt die Fühler (ändert V und J, gibt den gleitenden Flugwert zurück)"""
    aus = luft.astype(float).copy(); wo = np.flatnonzero(np.abs(np.diff(luft[:, 0])) > .5) + 1
    for i in wo:
        if i < 2:
            continue
        ab = lambda N: (lambda q: np.where(zf < zf[i] - 1e-6, 0, 1 - q * q * (3 - 2 * q))[:, None])(np.clip((zf - zf[i]) / N, 0, 1))
        rest = lambda q: np.clip(2 * q[i - 1] - q[i - 2] - q[i], -9, 9)
        def achsen():
            u, f = nrm(V[:, 3]), nrm(V[:, 4]); u = nrm(u - f * dot(u, f)); return np.stack([np.cross(f, u), u, f], 1)
        A0 = achsen(); lok = lambda q: np.einsum("tij,tj->ti", A0, q)
        JL = [lok(J[:, k] - V[:, 1]) for k in range(J.shape[1])]; VL = {k: lok(V[:, k] - (V[:, 1] if k < 3 else 0)) for k in (0, 2, 5, 6)}
        rang = np.argsort([-float(JL[k * 3][i - 1, 2]) for k in range(6)]); dauer = np.empty(J.shape[1])
        for r_, k in enumerate(rang):
            dauer[k * 3:k * 3 + 3] = (6, 7.5, 9)[r_ // 2]
        dauer[18:] = 13
        V[:, 1] += rest(V[:, 1]) * ab(8)
        for k in (3, 4):
            V[:, k] = nrm(V[:, k] + rest(V[:, k]) * ab(10))
        A1 = achsen(); welt = lambda q: np.einsum("tij,ti->tj", A1, q)
        for k in range(J.shape[1]):
            J[:, k] = V[:, 1] + welt(JL[k] + rest(JL[k]) * ab(dauer[k]))
        for k, q in VL.items():
            q = q + rest(q) * ab(11); V[:, k] = V[:, 1] + welt(q) if k < 3 else nrm(welt(q))
        aus = np.where(zf[:, None] < zf[i] - 1e-6, aus, luft[i] + (luft[i - 1] - luft[i]) * ab(9))
        if os.environ.get("ZAHLEN"):
            print("HALTUNG wechselt bei", zf[i] / RATE, "s, Sprung Rumpf", np.round(rest(V[:, 1]), 3), "Glieder", round(float(max(np.abs(rest(q)).max() for q in JL)), 3))
    return aus


def am_blatt(V, J, luft, G):
    """Füße der Königin auf die beiden Blattränder setzen, damit man sie greifen sieht; Fühler tasten nach vorn (ändert J)"""
    v_, c, ra, qu, au = am_halm(); rs = np.linalg.norm(v_[:, :14] - c[:, None], axis=2).mean(1); rs = np.interp(np.linspace(0, 1, len(rs)) * 1.13, np.linspace(0, 1, len(rs)), rs); T, up, f = V[:, 1], nrm(V[:, 3]), nrm(V[:, 4]); up = nrm(up - f * dot(up, f)); sv = np.cross(f, up)
    w = np.clip((.75 - up[:, 1:2]) / .4, 0, 1) * (1 - luft); w = w * w * (3 - 2 * w)
    an = lambda y, a: np.stack([np.interp(y, c[:, 1], a[:, i]) for i in range(a.shape[1])], 1)
    i0 = np.argmax(w[:, 0] > .9); rang = np.argsort([-float(((J[i0, k * 3] - T[i0]) * f[i0]).sum()) for k in range(6)])
    for r_, k in enumerate(rang):
        p = r_ // 2; h, fu = J[:, k * 3], J[:, k * 3 + 2]; sd = np.sign(np.median(((h - T) * sv).sum(1)))
        s = dot(fu - T, f) + (.11, -.05, -.17)[p] * G; y = (T + f * s)[:, 1]
        m_, ha, q_, a_ = an(y, c), an(y, ra[:, None]), an(y, qu), an(y, au); sq = np.sign(dot(q_, sv)) * sd
        y0 = fu[:, 1]; hub = np.clip(np.linalg.norm(fu - an(y0, c), axis=1, keepdims=True) - an(y0, rs[:, None]) - .006, 0, .12)
        neu = m_ + q_ * sq * np.minimum(ha * .86, (.115, .150, .135)[p] * G) + a_ * (.040 + ha * .11 + hub + .003 * G)
        kn = (h + neu) * .5 + up * (.034, .036, .036)[p] * G + sv * sd * (.046, .036, .026)[p] * G + f * (.012, 0, -.014)[p] * G
        J[:, k * 3 + 2] = fu * (1 - w) + neu * w; J[:, k * 3 + 1] = J[:, k * 3 + 1] * (1 - w) + kn * w
    if os.environ.get("ZAHLEN"):
        y = T[:, 1]; m_, a_, q_ = an(y, c), an(y, au), an(y, qu); d_ = dot(T - m_, a_)[:, 0]; l_ = dot(T - m_, q_)[:, 0]
        print("G", G, "Spitze", c[-1], "ra", ra[::8])
        for i in range(0, len(T), 6):
            print("%6.1f y %.2f vor %.3f quer %.3f luft %.2f w %.2f  Fuesse %s" % (ZF[0] + i * (ZF[-1] - ZF[0]) / (len(ZF) - 1), y[i], d_[i], l_[i], luft[i, 0], w[i, 0], " ".join("%.3f" % dot(J[i, k * 3 + 2] - T[i], f[i])[0] for k in range(6))))
        sys.exit()
    # Abflug: im Spiel führt der Weg durch den Halm. Solange sie neben oder unter der Blattspitze ist, bleibt sie davor
    st = lambda x, a, b: (lambda t_: t_ * t_ * (3 - 2 * t_))(np.clip((x - a) / (b - a), 0, 1))
    y = T[:, 1]; m_, a_, q_ = an(y, c), an(y, au), an(y, qu); d_ = dot(T - m_, a_); l_ = np.abs(dot(T - m_, q_))
    vor = np.maximum(0, .32 - d_) * (1 - st(l_, .5, 2.4)) * (1 - st(y[:, None], c[-1, 1] + .2, c[-1, 1] + 1.5)) * (luft > .5)
    from scipy.ndimage import gaussian_filter1d
    vor = gaussian_filter1d(vor, 2.0, axis=0, mode="nearest") * a_; V[:, 0:3] += vor[:, None]; J += vor[:, None]
    for k in (18, 21):
        b_, e_, sp = J[:, k], J[:, k + 1], J[:, k + 2]; sd = np.sign(np.median(((e_ - V[:, 0]) * sv).sum(1)))
        ta = nrm(sp - e_); ta = ta - ta.mean(0)                                     # vom Tasten bleibt die Bewegung, nicht die eingerollte Haltung
        ls = np.linalg.norm(e_ - b_, axis=1, keepdims=True); en = b_ + nrm(f * .55 + sv * sd * .78 + up * .30 + ta * .12) * ls; J[:, k + 1] = e_ * (1 - w) + en * w      # Schaft schräg zur Seite, Geißel im Knick nach vorn
        zi = en + nrm(f * .97 + sv * sd * .02 - up * .30 + ta * .45) * .150 * G
        J[:, k + 2] = sp * (1 - w) + zi * w


def tiere(koll):
    tier.FILM, tier.SCHLIEREN = True, .16; tier.NICK, tier.KIEFERHANG = {0: ((14, 26), 20), 1: ((float(os.environ.get("NICK", 2)), 24), 6), 2: ((12, 14), 26)}.get(EINST, ((22, 26), 28))
    tier.AMBODEN = EINST in (0, 3); tier.KOPFHAAR = .70; tier.DUNKEL = {1: .4, 2: .4, 3: .6, 4: .6}.get(EINST, 1.0); tier.AUGSPEC, tier.AUGRAU = {0: .10, 3: .07}.get(EINST, .05), .20; tier.FLAUM = {1: .85, 2: .85, 3: .8, 4: .70}.get(EINST, 1.0); tier.BRUSTHAAR = {0: .35, 3: .80, 1: .35, 2: .30}.get(EINST, .22); tier.KOPFRAU = {0: .0, 3: .0}.get(EINST, .045); tier.GLANZ = {0: .15, 3: .22}.get(EINST, .22); tier.KORNUNG = {0: .00026, 3: .00026, 1: .0003, 2: .0003}.get(EINST, .00014); tier.FUSSDICKE = .82; tier.SCHLEIER = {1: 0.0, 2: .012}.get(EINST, 0.0); tier.SPREIZ = {1: 1.0, 0: .20}.get(EINST, .10); tier.TRUEB = {0: .8, 1: .08, 2: .15, 3: .06}.get(EINST, .5); tier.HAUTRAU = {3: .17, 0: .20}.get(EINST, .07); tier.KNITTER = {3: .012, 2: .010}.get(EINST, .032); tier.ADER = {1: .74, 2: .45, 0: .62}.get(EINST, .94); tier.HEBEN = {1: .30, 0: .24}.get(EINST, .16)
    tier.TOENUNG = {1: (.66, .60, .50), 2: (.66, .58, .46)}.get(EINST, (.945, .91, .85)); tier.HAUTGLANZ = {0: .007, 1: .022, 2: .02, 3: .020}.get(EINST, .022); tier.AUGE = (.16, .05, 1.45) if EINST in (1, 2) else (.22, .05, 1.45); tier.RANDGLANZ = {3: .17, 1: .08, 0: .03, 2: .06}.get(EINST, .15); tier.AUGENFARBE = (.0036, .0030, .0028)
    [setattr(tier, k_, float(v_)) for k_, v_ in (q_.split("=") for q_ in os.environ.get("HAUT", "").split())]          # Proben: einzelne Werte der Flügelhaut von außen
    tier.RAND = (.45, (.070, .044, .026)) if EINST not in (1, 2) else (.45, (.050, .031, .019)); tier.KNIE = {1: -.04}.get(EINST, .16); tier.RAUH = {1: .055, 2: .045, 0: .0, 3: .0}.get(EINST, 0.0); tier.HAARHELL = {1: .16, 2: .18, 4: .30, 0: .38, 3: .42}.get(EINST, .85); tier.LEIBHAAR = {1: .40, 2: .35, 4: .35, 0: .18, 3: .45}.get(EINST, .75)
    Z = tier.Zoo(koll)
    DE = Decke()
    ids = {}
    for i, k in enumerate(K):
        for n, w in k["tiere"].items():
            ids.setdefault(n, []).append((i, w))
    fein = grob = 0; LOS = []
    for n, L in ids.items():
        D = np.array([w for _, w in L]); ix = np.array([i for i, _ in L])
        art = "AKM"[int(D[0, 0])]; G = D[0, 1]
        V = D[:, 8:].reshape(len(D), -1, 3)
        T = V[:, 1]
        v = B(T) - CP[ix]; l = np.linalg.norm(v, axis=1); w_ = np.arccos(np.clip((v * CD[ix]).sum(1) / l, -1, 1))
        da = (w_ < FOV * .62 + np.arctan2(.6 * G, l)) | (np.linalg.norm(B(T) - FP[ix], axis=1) < 2.5)
        if not da.any() and n != "1":
            continue
        if EINST == 0 and n != "1" and "1" in ids:   # wer mitten in der Königin steckt, bleibt weg
            kq = {i: np.array(w) for i, w in ids["1"]}; ab_ = [min(np.linalg.norm(V[t_, q_] - kq[i][8:].reshape(-1, 3)[p_]) for q_ in range(3) for p_ in range(3)) for t_, i in enumerate(ix) if i in kq]
            if os.environ.get("ZAHLEN"): print("ABSTAND", n, art, round(float(min(ab_, default=9)), 3), "G", G)
            if min(ab_, default=9) < float(os.environ.get("NAHBEI", .16)):
                continue
        if EINST == 2 and n != "1" and "1" in ids:   # Männchen halten Abstand: im Bild steckte sonst ein Fühler scheinbar im Hinterleib der Königin
            kq = {i: np.array(w)[8:].reshape(-1, 3)[1] for i, w in ids["1"]}; ab_ = [(np.linalg.norm(V[t_, 1] - kq[i]), t_, i) for t_, i in enumerate(ix) if i in kq]
            if ab_ and min(ab_)[0] < .95:
                d_, t_, i = min(ab_); w_ = (V[t_, 1] - kq[i]) * [1, .15, 1]; V = V + w_ / max(np.linalg.norm(w_), 1e-6) * (.98 - d_); print("Abstand", n, round(float(d_), 2))
        # Relief des Bodens unter die Füße legen
        luft = D[:, 2:3]
        V = V.copy(); J = V[:, 7:]
        boden = (EINST in (0, 3) or (EINST == 4 and n != "1")) * (1 - luft) if n != "1" or EINST != 1 else 0 * luft
        if EINST == 1 and n != "1":
            boden = 1 - luft
        if n == "1" and np.any(boden):               # im Spiel stehen die Beine eng unter der Königin; echte stehen breit, vorn nach vorn, hinten nach hinten. Feste Zugabe je Bein, darum rutscht kein Fuß
            vo_ = V[:, 4] * [1, 0, 1]; vo_ = vo_ / np.linalg.norm(vo_, axis=1, keepdims=True); se_ = np.stack([-vo_[:, 2], 0 * vo_[:, 0], vo_[:, 0]], 1); br_ = float(os.environ.get("BREIT", 1)) * G * boden
            for k_ in range(6):
                c_ = J[:, k_ * 3] - V[:, 1]; sd_ = np.sign(np.median((c_ * se_).sum(1))); la_ = np.median((c_ * vo_).sum(1)) / G; rg_ = 1 if la_ > .015 else -1 if la_ < -.015 else 0
                zu_ = se_ * sd_ * {1: .038, 0: .040, -1: .034}[rg_] + vo_ * {1: .040, 0: .004, -1: -.046}[rg_]
                fz_ = zu_ * br_; still = np.r_[False, np.linalg.norm(np.diff(J[:, k_ * 3 + 2], axis=0), axis=1) < 2e-4]; still[:-1] |= still[1:]; w_ = np.flatnonzero(np.diff(np.r_[0, still.astype(int), 0]))
                if len(w_):                          # solange der Fuß steht, bleibt seine Zugabe fest, im Schritt gleitet sie zur nächsten
                    kn_ = np.concatenate([[p0, p1 - 1] for p0, p1 in w_.reshape(-1, 2)]); we_ = np.concatenate([[fz_[p0:p1].mean(0)] * 2 for p0, p1 in w_.reshape(-1, 2)]); fz_ = np.stack([np.interp(np.arange(len(fz_)), kn_, we_[:, q_]) for q_ in range(3)], 1)
                J[:, k_ * 3 + 2] += fz_; J[:, k_ * 3 + 1] += (zu_ * .45 + np.array([0, -.006, 0])) * br_
        if np.any(boden):
            fu = [2, 5, 8, 11, 14, 17]
            dz = DE(DE.fuss, J[:, fu, 0], J[:, fu, 2]) - GRUND(J[:, fu, 0], J[:, fu, 2]) + (.013 if n == "1" else .004)          # die Fußglieder der Königin liegen auf den Krümeln statt darin zu verschwinden
            frei = (DE(DE.leib, V[:, :3, 0], V[:, :3, 2]) + np.array([.030, .034, .036 if art != "K" else .06]) * G - V[:, :3, 1]).max(1, keepdims=True)
            dz = np.where(np.abs(J[:, fu, 1] - GRUND(J[:, fu, 0], J[:, fu, 2])) < .6, dz, 0) * boden
            mi = np.maximum(dz.mean(1, keepdims=True), np.where(np.abs(frei) < .3, frei, 0) * boden)
            mi = mi + (.020 * G if n == "1" else 0) * boden          # die Königin trägt ihren Körper frei über dem Boden
            kern = np.ones(9) / 9
            mi = np.convolve(np.pad(mi[:, 0], 4, mode="edge"), kern, "valid")[:, None]
            V[:, 0:3, 1] += mi
            J[:, 18:, 1] += mi
            for q, f in enumerate(fu):
                J[:, f - 2, 1] += mi[:, 0]; J[:, f - 1, 1] += mi[:, 0] * .6 + dz[:, q] * .4; J[:, f, 1] += dz[:, q]
            for q in (20, 23):
                J[:, q, 1] = np.maximum(J[:, q, 1], np.where(boden[:, 0] > 0, hoch(J[:, q, 0], J[:, q, 2]) + .012 * G, -99))
        if EINST == 4 and n == "1":                  # im Spiel schweben die Füße einen halben Millimeter über dem Glas
            hub = []
            for f_ in range(2, 18, 3):               # jeder Fuß steht auf dem Sandbett, im Schritt hebt er sich wie gerechnet
                d_ = J[:, f_, [0, 2]] - _ta[[0, 2]]; a_ = d_ @ _tb[[0, 2]]; q_ = d_ @ np.array([_tb[2], -_tb[0]]); w_ = np.clip((13.95 - a_) / .5, 0, 1); im = a_ < 13.4
                h_ = J[:, f_, 1] - _ta[1] - a_ * _tb[1]; bo = np.percentile(h_[im], 20) if im.any() else -.75
                h2 = (bett(a_, q_) + .006 - bo) * w_ * w_ * (3 - 2 * w_); hub.append(h2)
                if os.environ.get("ZAHLEN"): print("FUSS", f_, "boden", round(float(bo), 3), "quer", q_[im].min() if im.any() else None, q_[im].max() if im.any() else None)
            u_ = np.mean(hub, 0); u_ = np.convolve(np.pad(u_, 6, mode="edge"), np.ones(13) / 13, "valid")[:, None]; V[:, 0:3, 1] += u_; J[:, 18:, 1] += u_
            for i_, f_ in enumerate(range(2, 18, 3)):
                J[:, f_ - 2, 1] += u_[:, 0]; J[:, f_ - 1, 1] += .5 * (u_[:, 0] + hub[i_]); J[:, f_, 1] += hub[i_]
        if EINST == 1 and n == "1":
            am_blatt(V, J, luft, G)
        if n == "1":
            luft = weich(V, J, luft, ZF[ix])
        t = dict(art=art, g=G, kopf=B(V[:, 0]), brust=B(V[:, 1]), leib=B(V[:, 2]), auf=B(V[:, 3]), vor=B(V[:, 4]), kopfvor=B(V[:, 5]), kopfauf=B(V[:, 6]), gelenke=B(J), luft=luft)
        if EINST == 2 and art != "A":                # in der Luft kippen sie mit dem Rücken etwas zur Kamera: man sieht die Flügel auf beiden Seiten
            ax = nrm(t["vor"]); u_ = nrm(t["auf"] - ax * dot(t["auf"], ax)); zk = CP[ix] - t["brust"]; zk = nrm(zk - ax * dot(zk, ax))
            wi = np.arctan2(dot(np.cross(u_, zk), ax), dot(u_, zk)); wi = 1.08 * np.sin(wi) * t["luft"] * (1 if n == "1" else .7)
            for q in ("auf", "vor", "kopfvor", "kopfauf"):
                t[q] = tier.dreh(t[q], ax, wi)
            for q in ("kopf", "leib"):
                t[q] = t["brust"] + tier.dreh(t[q] - t["brust"], ax, wi)
            t["gelenke"] = np.stack([t["brust"] + tier.dreh(t["gelenke"][:, j] - t["brust"], ax, wi) for j in range(t["gelenke"].shape[1])], 1)
        nah = l[da].min() if da.any() else 1
        haar = nah < (11 if EINST != 2 else 16 if n == "1" else 9) and "fell" not in OHNE
        fein += haar; grob += not haar
        zf = ZF[ix]
        if os.environ.get("BEINZAHLEN") and n == "1":
            i_ = len(zf) // 2; Jb = tier.beine(t["gelenke"], t["brust"], nrm(t["vor"]), nrm(t["auf"]), G, art, t["luft"])[i_]; vo = nrm(t["vor"])[i_]; au = nrm(t["auf"])[i_]; sv = np.cross(vo, au); T_ = t["brust"][i_]; dk_ = lambda q: np.round([np.dot(q - T_, sv) / G, np.dot(q - T_, vo) / G, (q[2] - float(hoch(q[None, 0], q[None, 1])[0])) / G], 3)
            print("G", G, "Brust über Boden", dk_(T_), "Kopf", dk_(t["kopf"][i_]), "Leib", dk_(t["leib"][i_]))
            for k_ in range(6): print("BEIN", k_, "Hüfte", dk_(Jb[k_ * 3]), "Knie", dk_(Jb[k_ * 3 + 1]), "Fuß", dk_(Jb[k_ * 3 + 2]))
            for k_ in range(6):          # rutscht ein stehender Fuß? Weg je Filmbild in Hundertstel Millimeter
                fu_ = t["gelenke"][:, k_ * 3 + 2]; hf_ = fu_[:, 2] - hoch(fu_[:, 0], fu_[:, 1]); we_ = np.linalg.norm(np.diff(fu_[:, :2], axis=0), axis=1) * 1000 / np.diff(zf); st_ = (hf_[1:] < .05) & (we_ < 40)
                print("RUTSCH", k_, "steht %.0f %%" % (100 * st_.mean()), "Weg Mitte %.1f, 95 %% %.1f" % (np.median(we_[st_]), np.percentile(we_[st_], 95)) if st_.any() else "")
            sys.exit()
        for name, lg in tier.ameise_teile(t):
            if not haar and nah > 30 and name in ("Kiefer",):
                continue
            Z.setze(name, lg, zf, haar)
        for sd, s_ in ((-1, 6), (1, 7)):
            if art == "A" or not D[:, s_].any():
                continue
            zw = np.arange(zf[0], zf[-1] + 1e-6, (.025 if n == "1" or haar else .125) if D[:, 4].max() > .02 else .5)       # Flügelschlag feiner abtasten
            f = lambda y: np.stack([np.interp(zw, zf, y[:, c]) for c in range(y.shape[1])], 1)
            sch = f(D[:, 4:5])
            pha = 2 * np.pi * ((.64 if EINST in (1, 2) else 1.37) * np.cumsum(np.gradient(zw)[:, None] * np.clip(sch * 1.3, 0, 1), axis=0) + (sum(map(ord, n)) * .37 % 1))      # je Bild knapp ein halber Schlag wie bei kurzer Belichtung: als Flügel zu erkennen, zur Spitze hin verwischt
            if EINST == 1:                           # beim Klettern liegen die Flügel schräg nach hinten, zum Abflug hin gehen sie auf
                u_ = np.clip((zw / RATE - 16.6) / 3.8, 0, 1)[:, None]; tier.SPREIZ = .58 + .42 * u_ * u_ * (3 - 2 * u_)
            lg = tier.fluegel_teile(f(t["brust"]), f(t["vor"]), f(t["auf"]), G, art, sd, f(D[:, 3:4]), sch, pha)
            an = np.interp(zw, zf, D[:, s_]) > .5
            for name, (o_, q_, g_) in lg:
                g_ = np.where(an[:, None], g_, g_ * 1e-4)
                ob_ = Z.setze(name, (o_, q_, g_), zw)
                if D[:, 4].max() > .02:
                    ob_.cycles.motion_steps = 5
                if art == "K" and an[0] and not an[-1]:
                    i = np.argmin(an) - 1; LOS.append((name, sd, zw[i], o_[i], q_[i], g_[i]))
            if n == "1" and sd == 1:                 # schlagende Flügel stehen als Schleier im Bild, ruhende sind klar
                for nt, tr_, kl_ in tier.REGLER:
                    letzt = None
                    for z in np.arange(math.floor(zf[0]), math.ceil(zf[-1]) + 1):
                        u = float(np.clip(np.interp(z, zf, D[:, 4]) * 2, 0, 1))
                        if u != letzt or EINST == 1 or z == math.ceil(zf[-1]):
                            tr_.default_value = .004 * tier.TRUEB + tier.SCHLEIER + u * ({1: .17 + .13 * float(np.interp(z, zf, luft[:, 0])), 2: .036, 3: .05, 0: .05}.get(EINST, .19) - tier.SCHLEIER); kl_.default_value = [a_ + (b_ - a_) * u for a_, b_ in zip(tier.TOENUNG, (.66, .58, .46) if EINST != 2 else (.60, .51, .40))] + [1]
                            tr_.keyframe_insert("default_value", frame=z); kl_.keyframe_insert("default_value", frame=z)
                        letzt = u
        # im Schwarm später dazugekommene oder verschwundene Tiere gibt es nur während ihrer Zeit; außerhalb hält die Kurve ihren Randwert
    # abgeworfene Flügel: lösen sich genau dort, wo sie saßen, kippen vom Körper weg und rutschen auf den Boden
    from scipy.spatial.transform import Rotation as Ro
    for name, sd, z0, o_, q_, g_ in LOS:
        R0 = Ro.from_quat(q_[[1, 2, 3, 0]]); v0 = -R0.as_matrix()[:, 1]            # Wurzel -> Spitze
        lang = abs(g_[1]); hinten = name == "FluegelH"
        r_ = nrm(np.array([v0[0], v0[1], 0.])); w = sd * (float(os.environ.get("KIPP", .75)) - .16 * hinten + .15 * (sd > 0))
        r_ = np.array([r_[0] * math.cos(w) - r_[1] * math.sin(w), r_[0] * math.sin(w) + r_[1] * math.cos(w), 0])
        ende = o_ + r_ * (.32 + .03 * hinten)          # weit genug weg, dass kein Flügel am Vorderbein zu hängen scheint
        st = ende[None, :] + r_ * np.linspace(0, .95, 12)[:, None] * lang
        bo = hoch(st[:, 0], st[:, 1]); x_ = np.linspace(0, .95, 12) * lang
        m_ = np.polyfit(x_, bo, 1); ende[2] = m_[1] + max(0, (bo - np.polyval(m_, x_)).max()) + .075 + .008 * hinten
        r2 = nrm(r_ + np.array([0, 0, m_[0]])); quer = nrm(np.cross(r2, [0, 0, 1.])); nor = nrm(np.cross(quer, r2) + quer * sd * .16)
        _, q1, _ = tier.lage(np.tile(ende, (2, 1)), np.tile(-r2, (2, 1)), np.tile(nor, (2, 1)), 1, 1, 1)
        rv = (Ro.from_quat(q1[0][[1, 2, 3, 0]]) * R0.inv()).as_rotvec()
        zz = np.concatenate([[z0 - 60, z0], z0 + np.arange(.5, 26, .5)]); s_ = np.clip((zz - z0) / 24, 0, None)
        dauer = .34 + .03 * hinten
        u = np.clip(s_ / dauer, 0, 1); fall = u ** 1.8; seit = u * u * (3 - 2 * u)
        ort = o_ + (ende - o_) * np.stack([seit, seit, fall], 1)
        ruhe = np.clip(s_ - dauer, 0, None); wippe = np.where(ruhe > 0, .10 * np.sin(ruhe * 26) * np.exp(-ruhe * 7), 0) + .22 * np.sin(math.pi * u) * u
        qq = (Ro.from_rotvec(r2 * (sd * wippe)[:, None]) * Ro.from_rotvec(rv * seit[:, None]) * R0).as_quat()[:, [3, 0, 1, 2]]
        vz = np.where((qq[1:] * qq[:-1]).sum(1) < 0, -1., 1.); qq[1:] *= np.cumprod(vz)[:, None]
        Z.setze(name, (ort, qq, np.where((zz > z0)[:, None], g_, g_ * 1e-4)), zz)
    print("Tiere: %d mit Fell, %d ohne; %d Objekte" % (fein, grob, Z.zahl), flush=True)


# ------------------------------------------------------------------ Licht, Kamera, Einstellungen
def licht():
    w = bpy.data.worlds.new("w"); sc.world = w
    w.use_nodes = True
    nt = w.node_tree; bg = next(n for n in nt.nodes if n.type == "BACKGROUND")
    env = nt.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(os.path.join(QU, "himmel.hdr"))
    mp, tc = nt.nodes.new("ShaderNodeMapping"), nt.nodes.new("ShaderNodeTexCoord")
    mp.inputs["Rotation"].default_value = (0, 0, -math.pi / 2 - (2 * math.pi * (.6003 - .5) - .62))
    nt.links.new(tc.outputs["Generated"], mp.inputs[0]); nt.links.new(mp.outputs[0], env.inputs[0])
    lim = nt.nodes.new("ShaderNodeMix"); lim.data_type, lim.blend_type = "RGBA", "DARKEN"
    lim.inputs[0].default_value = 1; lim.inputs[7].default_value = (6, 6, 6, 1) if EINST in (1, 2) else (14, 14, 14, 1)
    nt.links.new(env.outputs[0], lim.inputs[6])
    warm = nt.nodes.new("ShaderNodeMix"); warm.data_type, warm.blend_type = "RGBA", "MULTIPLY"
    warm.inputs[0].default_value = 1; warm.inputs[7].default_value = (1.06, 1.0, .90, 1)
    # der Himmel spiegelt sich sonst als kräftig blauer Fleck im Glas und färbt den schwarzen Panzer stahlblau; im Bild selbst bleibt er blau
    hs = nt.nodes.new("ShaderNodeHueSaturation"); hs.inputs["Saturation"].default_value = {1: .20, 2: .20, 4: .25}.get(EINST, .40); nt.links.new(lim.outputs[2], hs.inputs["Color"])
    if EINST != 4:
        lp = nt.nodes.new("ShaderNodeLightPath"); om = nt.nodes.new("ShaderNodeMath"); om.operation = "SUBTRACT"; om.inputs[0].default_value = 1; nt.links.new(lp.outputs["Is Camera Ray"], om.inputs[1]); nt.links.new(om.outputs[0], hs.inputs["Fac"])
    nt.links.new(hs.outputs[0], warm.inputs[6]); nt.links.new(warm.outputs[2], bg.inputs[0]); bg.inputs[1].default_value = {0: 1.35, 1: 1.9, 2: 1.9, 3: 1.35, 4: 1.7}[EINST]
    if EINST in (1, 2):                              # im Panzer spiegeln sich Himmel und Wiese statt einer Lampe, dafür kräftiger
        lp = nt.nodes.new("ShaderNodeLightPath"); mu = nt.nodes.new("ShaderNodeMath"); mu.operation = "MULTIPLY_ADD"; nt.links.new(lp.outputs["Is Glossy Ray"], mu.inputs[0]); mu.inputs[1].default_value = float(os.environ.get("HIMMEL", .3 if EINST == 1 else .2)); mu.inputs[2].default_value = 1.9; nt.links.new(mu.outputs[0], bg.inputs[1])
    if EINST in (0, 3):                              # der ganze Himmel als gleichmäßiger Spiegel macht aus dem Panzer graues Metall: er bleibt dunkel, nur Sonne und Kantenlicht glänzen
        lp = nt.nodes.new("ShaderNodeLightPath"); mu = nt.nodes.new("ShaderNodeMath"); mu.operation = "MULTIPLY_ADD"; nt.links.new(lp.outputs["Is Glossy Ray"], mu.inputs[0]); mu.inputs[1].default_value = -1.0; mu.inputs[2].default_value = 1.35; nt.links.new(mu.outputs[0], bg.inputs[1])
    if EINST == 4:                                   # Himmelslücken zwischen dem Gras spiegelten sich als weiße Papierfetzen im Glas
        lp = nt.nodes.new("ShaderNodeLightPath"); mu = nt.nodes.new("ShaderNodeMath"); mu.operation = "MULTIPLY_ADD"; nt.links.new(lp.outputs["Is Glossy Ray"], mu.inputs[0]); mu.inputs[1].default_value = -.95; mu.inputs[2].default_value = 1.7; nt.links.new(mu.outputs[0], bg.inputs[1])
    s = bpy.data.lights.new("sonne", "SUN"); s.energy, s.angle, s.color = 34, .012, (1.0, .80, .54); s.specular_factor = {0: .40, 3: .65, 1: .28, 2: .30}.get(EINST, 1.0)      # am Boden fällt die Sonne flach auf Panzer und Flügel: volle Spiegelung brennt weiße Flecken hinein
    o = bpy.data.objects.new("sonne", s)
    so = np.array(S["sun"], float); so /= np.linalg.norm(so)          # tief stehende Abendsonne: Streiflicht über den Boden, Lichtsaum um die Tiere
    ho = math.radians({0: 27, 1: 24, 2: 24, 3: 34, 4: 36}[EINST]); q_ = math.hypot(so[0], so[2])
    so = np.array([so[0] / q_ * math.cos(ho), -math.sin(ho), so[2] / q_ * math.cos(ho)])
    if EINST in (1, 2):                              # Halm, Flug: Sonne streift von der Kameraseite über das Blatt: Haare leuchten auf, das Tier wirft Schatten aufs Blatt
        v_ = nrm(np.array([[CD[:, 0].mean(), CD[:, 1].mean(), 0.]]))[0]; q_ = np.cross(v_, [0, 0, 1.]); az, ho = [float(x) for x in os.environ.get("SONNE", "62 34" if EINST == 1 else "84 36").split()]
        h_ = v_ * math.cos(math.radians(az)) + q_ * math.sin(math.radians(az)); so = np.array([h_[0] * math.cos(math.radians(ho)), -math.sin(math.radians(ho)), h_[1] * math.cos(math.radians(ho))])
    o.rotation_euler = Bv(so).to_track_quat("-Z", "Y").to_euler(); sc.collection.objects.link(o)


def rauschen(t, saat):
    i = np.floor(t).astype(int); r = np.random.default_rng(saat).uniform(-1, 1, 4096); f = t - i; f = f * f * (3 - 2 * f)
    return r[i % 4096] * (1 - f) + r[(i + 1) % 4096] * f


def kamera():
    cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
    # Kamera aus der Hand am Schienenstativ: winziges Zittern, Schärfe zieht minimal nach
    zz = [sum(a * rauschen(ZT * f + 100, 40 + k * 7 + j) for j, (f, a) in enumerate(((.7, 1), (1.9, .45), (4.3, .16)))) for k in range(4)]
    seite = nrm(np.cross(CD, [0, 0, 1.0])); hoch_ = np.cross(seite, CD)
    ziel = CP + CD + seite * (zz[0] * .0032)[:, None] + hoch_ * (zz[1] * .0032)[:, None]
    ort = CP + seite * (zz[2] * .018)[:, None] + hoch_ * (zz[3] * .012)[:, None]
    ort[:, 2] = np.maximum(ort[:, 2], hoch(ort[:, 0], ort[:, 1]) + .45)
    q = tier.lage(ort, ziel - ort, np.tile([0.0, 0, 1], (len(ort), 1)), 1, 1, 1)[1]           # Teil-Achsen: Blick = +y, oben = +z
    from scipy.spatial.transform import Rotation
    R = Rotation.from_quat(q[:, [1, 2, 3, 0]]) * Rotation.from_euler("x", 90, degrees=True)
    q = R.as_quat()[:, [3, 0, 1, 2]]; v = np.where((q[1:] * q[:-1]).sum(1) < 0, -1.0, 1.0); q[1:] *= np.cumprod(v)[:, None]
    co.rotation_mode = "QUATERNION"; co.location, co.rotation_quaternion = ort[0], q[0]
    tier.schluessel(co, ZF, [("location", ort), ("rotation_quaternion", q)])
    cam.clip_start, cam.clip_end = .05, 8000
    cam.dof.use_dof = True
    blur = {0: .085, 1: .25, 2: .30, 3: .33, 4: .27}[EINST] * .85
    linse = cam.sensor_width * .5 / np.tan(FOV * .5 * ZOOM)          # gleiche Öffnung bei jeder Brennweite
    cam.dof.aperture_blades = 0                    # runde Blende: mit Lamellen bekommt ein leicht unscharfer Hinterleib gerade Kanten
    tier.schluessel(cam, ZF, [("lens", linse), ("dof.aperture_fstop", linse * .001 / (2 * .15 * blur)), ("dof.focus_distance", FOK * (1 + .004 * zz[0]))])
    fill = K[0]["fill"] * 1.3 + {0: 2.0, 1: 1.4, 2: 1.0, 3: 2.0, 4: 3.2}[EINST]
    li = bpy.data.lights.new("aufheller", "AREA"); li.shape, li.size = "DISK", 5.0
    lo = bpy.data.objects.new("aufheller", li); lo.parent = co; lo.location = (-3.2, 2.6, 1.0)
    f0 = float(FOK.mean()); lo.rotation_euler = (Vector((0, 0, -f0)) - lo.location).to_track_quat("-Z", "Y").to_euler()
    li.energy = .55 * fill * math.pi * (f0 ** 2 + 18); li.color = (1, .95, .88)
    li.specular_factor = 0; lo.visible_camera = False; sc.collection.objects.link(lo)
    # Kantenlicht von hinten: zeichnet Umriss, Haare und Flügelränder nach
    ka = bpy.data.lights.new("kante", "AREA"); ka.shape, ka.size, ka.size_y = "RECTANGLE", 3.2, 1.2
    if EINST in (1, 2):                              # weiche große Fläche: der Glanz läuft aus wie unter hellem Himmel, statt als Kästchen auf dem Hinterleib zu stehen
        ka.shape, ka.size, ka.size_y = "ELLIPSE", 4.4, 1.7
    ko = bpy.data.objects.new("kante", ka); ko.parent = co; ko.location = (2.6, 3.0, -f0 - 3.2)
    ko.rotation_euler = (Vector((0, 0, -f0)) - ko.location).to_track_quat("-Z", "Y").to_euler()
    ka.energy, ka.color = {0: 900, 1: 850, 2: 1100, 3: 900, 4: 950}[EINST], (1.0, .84, .62)
    ka.specular_factor = {0: .15, 3: .45}.get(EINST, 1.0)
    ko.visible_camera = False; sc.collection.objects.link(ko)


def schweben():
    """Pollen und Staub in der Luft, im Gegenlicht als Lichtpunkte"""
    m = Mat("pollen"); m.b.inputs["Base Color"].default_value = (.9, .82, .6, 1); m.b.inputs["Roughness"].default_value = .8
    tr = m.n("ShaderNodeBsdfTranslucent"); tr.inputs[0].default_value = (1, .9, .65, 1); mx = m.n("ShaderNodeMixShader"); mx.inputs[0].default_value = .6
    m.l(m.b.outputs[0], mx.inputs[1]); m.l(tr.outputs[0], mx.inputs[2]); m.l(mx.outputs[0], m.out.inputs[0])
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=.5); o = bpy.context.object; o.data.materials.append(m.m); sc.collection.objects.unlink(o) if False else None
    r = np.random.default_rng(12); n = 260
    c, d = (FP if EINST != 2 else CP + CD * 9), CD
    mi = c.mean(0); g_ = .0035 * 3.0 ** r.random(n)
    p = mi + r.uniform(-1, 1, (n, 3)) * [13, 13, 6]
    for i in range(n):
        x = o if i == 0 else bpy.data.objects.new("pollen", o.data)
        if i:
            sc.collection.objects.link(x)
        z_ = ZT - ZT[0] + 50
        w = p[i] + np.stack([.35 * (z_ - 50) + .5 * rauschen(z_ * .4, i * 3), .15 * (z_ - 50) + .5 * rauschen(z_ * .33, i * 3 + 1), .35 * rauschen(z_ * .3, i * 3 + 2)], 1)
        x.location = w[0]; x.scale = [g_[i]] * 3
        tier.schluessel(x, ZF[::4], [("location", w[::4])])


# ------------------------------------------------------------------ Aufbau
licht()
_n = FOK < 15                           # am Anfang der Landung ist sie noch hoch am Himmel und scharf auf 170 cm: das zählt nicht für den Boden
mi = FP[_n].mean(0) if _n.any() else FP.mean(0); spur = FP[_n if _n.any() else slice(None), :2]
if EINST != 2:
    E = erde()
    x0, y0 = spur.min(0) - 5.5; x1, y1 = spur.max(0) + 5.5
    d = .022 if EINST != 1 else .06
    gx, gy = np.arange(x0, x1, d), np.arange(y0, y1, d)
    if len(gx) * len(gy) > 700000:
        d *= math.sqrt(len(gx) * len(gy) / 700000); gx, gy = np.arange(x0, x1, d), np.arange(y0, y1, d)
    gitter_mesh("boden_nah", gx, gy, E)
    wx, wy = np.arange(-63, 46, .22), np.arange(-25, 73, .22)
    X, Y = np.meshgrid(wx, wy)
    innen = (X > x0 + .5) & (X < gx[-1] - .5) & (Y > y0 + .5) & (Y < gy[-1] - .5)
    gitter_mesh("boden_fern", wx, wy, E, loch=innen * .6)
    ra = float(np.max(np.linalg.norm(spur - mi[:2], axis=1)))
    if EINST == 0:
        n = sand((0, 0), 5.6, 420000, .012, .065, 1, lambda x, y: np.clip(1.25 - np.hypot(x, y) / 6.5, 0, 1) * (np.hypot(x, y) > .75))
        n += sand((0, 0), 11, 90000, .014, .06, 2) + sand((0, 0), 9, 900, .07, .22, 8) + sand((0, 0), 12, 500, .2, .7, 18, lambda x, y: (np.hypot(x, y) > 6) * 1.0)
        n += sand((0, 0), 4.6, 620000, .0035, .012, 31)                        # Staub und feinste Krümel zwischen den Brocken
        natur.nadeln((0, 0), 9, 70, 41, hoch, sc.collection, lambda o, x, y: np.hypot(x, y) > 1.6 and not verdeckt(o.data, o.matrix_world))
        streugut((0, 0), 14, 22, 2.0, lambda x, y: np.hypot(x, y) > 5.2)
    elif EINST in (3, 4):
        weg_ = lambda x, y: np.min(np.hypot(x[:, None] - spur[None, ::12, 0], y[:, None] - spur[None, ::12, 1]), 1)
        fl_ = lambda r: ((ra + r) / (.8 + r)) ** 2 if EINST == 3 else (4.2 if r < 7 else 2.6)          # gleiche Dichte wie in der abgenommenen Probe (Weg 0,8 cm)
        n = sand(mi[:2], ra + 6, int(170000 * fl_(6)), .014, .075, 3, lambda x, y: np.clip(.75 + .4 * np.sin(x * 1.3) * np.sin(y * 1.1 + 1), .3, 1))
        n += sand(mi[:2], ra + 8, int(14000 * fl_(8)), .06, .20, 4, lambda x, y: np.clip(.35 + .6 * np.sin(x * .9 + 2) * np.sin(y * .8), .1, 1) * (weg_(x, y) > .35) * ~(stoert(np.stack([x, y, hoch(x, y)], 1), .1, .16) & (weg_(x, y) > 9e9)))
        n += sand(mi[:2], ra + 9, int(900 * fl_(9)), .2, .75, 9, lambda x, y: (weg_(x, y) > 1.0) * ~stoert(np.stack([x, y, hoch(x, y)], 1), .5, .5) * 1.0)
        n += sand(mi[:2], ra + 2.6, int(300000 * fl_(2.6)), .0035, .012, 31)
        n += sand(mi[:2], ra + 2.4, int(260000 * fl_(2.4)), .009, .030, 37)          # Krümel in den Lücken: blanke Bodenstellen sahen im Streiflicht wie zerrissenes Papier aus
        natur.nadeln(mi[:2], ra + 7, 60, 41, hoch, sc.collection, lambda o, x, y: weg_(np.array([x]), np.array([y]))[0] > 1.0 and not am_glas(np.array([x]), np.array([y]))[1][0] and not verdeckt(o.data, o.matrix_world))
        streugut(mi[:2], ra + 8, 21, 1.6, lambda x, y: weg_(x, y) > 1.3)
    else:
        n = sand(mi[:2], 8, 6000, .04, .14, 5)
    fasern(mi[:2], ra + 7, 900, 6)
    print("Körner:", n, flush=True)
pflanzen()
if EINST in (0, 1):
    halm()
if EINST in (3, 4):
    reagenzglas()
tiere(sc.collection)
kamera()
schweben()

sc.render.engine = "CYCLES"
c = sc.cycles
c.samples, c.use_denoising, c.max_bounces, c.transparent_max_bounces = PROBEN, True, 7 if EINST < 4 else 14, 48
c.diffuse_bounces, c.glossy_bounces, c.transmission_bounces = 2, 2 if EINST < 4 else 6, 12
c.use_adaptive_sampling, c.adaptive_threshold = True, .02
if "tempo" in OHNE:                       # Rechnen ohne Grafikkarte: weiteres Umgebungslicht nur genähert
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces = 5 if EINST < 4 else 14, 1, 1 if EINST < 4 else 6
    c.use_fast_gi, c.fast_gi_method, c.ao_bounces_render = True, "REPLACE", 1
    sc.world.light_settings.ao_factor, sc.world.light_settings.distance = .7, 1.5
c.sample_clamp_indirect, c.sample_clamp_direct = 6, 60
c.caustics_reflective = c.caustics_refractive = False
c.use_animated_seed = True if hasattr(c, "use_animated_seed") else None
c.pixel_filter_type if False else None
sc.render.use_persistent_data = True
sc.render.use_motion_blur, sc.render.motion_blur_shutter = "unschaerfe" not in OHNE, {0: .16, 3: .18, 4: .18, 2: .24}.get(EINST, .30)          # am Boden kürzer belichtet, sonst verwischt der Kameraschwenk die Krumen zu Schuppen
sc.render.resolution_x, sc.render.resolution_y = BREITE, int(BREITE * 9 / 16) // 2 * 2
sc.render.fps = RATE
sc.render.image_settings.file_format, sc.render.image_settings.color_depth, sc.render.image_settings.color_mode = "OPEN_EXR", "16", "RGB"
sc.render.image_settings.exr_codec = "DWAA"
if FAEDEN:
    sc.render.threads_mode, sc.render.threads = "FIXED", FAEDEN
for n_ in ("aufheller", "kante"):         # Lampen nie als eckige oder runde Fläche spiegeln: im Panzer sah das nach Studio aus, im Glas nach Papierfetzen
    o_ = bpy.data.objects.get(n_)
    if o_ and EINST in (1, 2, 4):
        o_.visible_glossy = o_.visible_transmission = False
if EINST in (0, 3):                       # Gras spiegelt sich im streifenden Winkel als grüner Schimmer auf dem schwarzen Panzer
    for o_ in bpy.data.objects:
        if o_.type == "MESH" and any(m_ and m_.name.startswith("scan_") and "chitin" not in m_.name for m_ in o_.data.materials):
            o_.visible_glossy = False
if os.environ.get("AUSSCHNITT"):          # nur ein Rechteck rechnen (x0 y0 x1 y1 von oben links, 0 bis 1): zum schnellen Prüfen
    x0_, y0_, x1_, y1_ = [float(x) for x in os.environ["AUSSCHNITT"].split()]
    sc.render.use_border, sc.render.border_min_x, sc.render.border_max_x, sc.render.border_min_y, sc.render.border_max_y = True, x0_, x1_, 1 - y1_, 1 - y0_
sc.frame_start, sc.frame_end = 0, 2000
if BLEND:
    sc.frame_start, sc.frame_end = F0, max(F0, F1 - 1)
    bpy.ops.file.pack_all()
    fehlt = [i.name for i in bpy.data.images if i.source == "FILE" and not i.packed_file]
    assert not fehlt, "nicht eingepackt: %s" % fehlt
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(BLEND), compress=True)
    print("gespeichert", BLEND, os.path.getsize(BLEND) // 1000000, "MB", flush=True)
    sys.exit()
import time
alle = list(range(F0, max(F0 + 1, F1), SCHRITT))
for f in alle[TEIL::TEILE]:
    p = os.path.join(ZIEL, "b_%05d.exr" % f)
    if os.path.exists(p):
        continue
    t_ = time.time()
    sc.frame_set(f)
    sc.render.filepath = p
    if os.environ.get("VERSTECK"):
        import re
        print(sorted({re.sub("[0-9.]+$", "", o.name) for o in bpy.data.objects}))
        for o in bpy.data.objects:
            o.hide_render = o.hide_render or bool(re.search(os.environ["VERSTECK"], o.name))
    bpy.ops.render.render(write_still=True)
    print("Bild %d %.1f s" % (f, time.time() - t_), flush=True)
