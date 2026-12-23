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
import nah                                                     # Körperteile für die Nahaufnahme, vor tier laden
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
_korn_film = korn_form


def korn_form(saat, eckig, lang, mat, fein=4):
    """eckige Körner für die Nähe: Bruchflächen mit abgeriebenen Kanten, flachen Muschelbrüchen und Grübchen statt glatter Flächen wie aus Papier gefaltet"""
    if not eckig:
        return _korn_film(saat, eckig, lang, mat)
    r = np.random.default_rng(saat); bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=fein, radius=1); o = bpy.context.object; me = o.data; n = len(me.vertices)
    v = np.empty(n * 3, np.float32); me.vertices.foreach_get("co", v); e = nrm(v.reshape(-1, 3))
    fl = nrm(r.normal(size=(15, 3))); ab = r.uniform(.66, 1.0, 15); c = np.maximum(e @ fl.T, 1e-3) / ab
    rad = ((c ** 30).sum(1) + .88 ** 30) ** (-1 / 30)                                       # Bruchflächen, weich verschnitten
    for k, a_, br in ((9, -.05, 5), (40, .022, 30), (170, -.012, 130), (420, .006, 380)):
        m_ = nrm(r.normal(size=(k, 3))); rad = rad + a_ * (np.exp(-((e[:, None] - m_[None]) ** 2).sum(-1) * br) * r.uniform(.3, 1, k)).sum(1)
    me.vertices.foreach_set("co", (e * rad[:, None] * [lang * .44, .44, .37]).astype(np.float32).ravel()); me.update()
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool)); me.materials.append(mat)
    return o


SAND = [("quarz", dict(farben=[(.40, .32, .23), (.46, .38, .29), (.34, .25, .16), (.44, .38, .31)], rau=.30, glas=.75), True, 1.2, .08),
        ("ocker", dict(farben=[(.27, .17, .09), (.34, .24, .145), (.20, .12, .065), (.38, .30, .21)], rau=.7, sss=.1), True, 1.25, .06),
        ("dunkel", dict(farben=[(.045, .038, .034), (.09, .078, .07), (.15, .13, .115)], rau=.6), True, 1.3, .05),
        ("erde1", None, False, 1.1, .48), ("erde2", None, False, 1.35, .33)]


def chitin(name, glied, skala=1.0):
    """Panzer nach Makrofotos: fast schwarz, blank, mit kleinen harten Glanzlichtern; Beine und Fühler dunkel bernstein, zu den Gelenken heller"""
    m = Mat(name); at = m.n("ShaderNodeAttribute", attribute_name="Maske"); c = m.n("ShaderNodeSeparateColor"); m.l(at.outputs["Color"], c.inputs[0])
    R, G, BEIN = c.outputs[0], c.outputs[1], at.outputs["Alpha"]; tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    gross, fein = m.noise(tc, 34 * skala, 5, .6), m.noise(tc, 420 * skala, 4, .7)
    k = m.ramp(gross, [(.30, (.0022, .0015, .0013)), (.55, (.0036, .0022, .0017)), (.78, (.0080, .0040, .0026))])
    # Beine: Mitte schwarzbraun, zu den Gelenken und Füßen gelbbraun durchscheinend (Alpha = Helligkeit aus nah.py)
    b = m.ramp(BEIN, [(.20, (.0045, .0028, .0020)), (.45, (.0095, .0052, .0031)), (.75, (.0150, .0078, .0042)), (1.0, (.0230, .0120, .0062))])
    b = m.mix(m.math("MULTIPLY", fein, .55), b, (.010, .006, .004))
    col = m.mix(m.math("MINIMUM", m.math("MULTIPLY", BEIN, 8), 1), k, b); col = m.mix(m.math("MULTIPLY", R, .6), col, (.060, .030, .014)); col = m.mix(G, col, (.0016, .0014, .0016))
    m.l(col, m.b.inputs["Base Color"])
    ra = m.math("ADD", .06, m.math("MULTIPLY", m.noise(tc, 90 * skala, 6, .75), .24)); ra = m.math("ADD", ra, m.math("MULTIPLY", BEIN, .08)); ra = m.math("SUBTRACT", ra, m.math("MULTIPLY", G, .16))
    m.l(ra, m.b.inputs["Roughness"]); m.b.inputs["IOR"].default_value = 1.56; m.b.inputs["Specular IOR Level"].default_value = .30
    m.b.inputs["Coat Weight"].default_value = .0
    m.l(m.math("MULTIPLY", m.math("MULTIPLY", BEIN, BEIN), .09), m.b.inputs["Subsurface Weight"]); m.b.inputs["Subsurface Radius"].default_value = (1, .55, .22); m.b.inputs["Subsurface Scale"].default_value = .012
    # Mikroskulptur: feines Netz (Schuppenmuster), Haarpunkte, flache Dellen; im Auge sechseckige Linsen
    mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, 2.6); m.l(tc, mp.inputs[0])
    vo = m.n("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE"); m.l(mp.outputs[0], vo.inputs["Vector"]); vo.inputs["Scale"].default_value = 950 * skala
    netz = m.math("MINIMUM", m.math("MULTIPLY", vo.outputs[0], 6), 1)
    h = m.math("ADD", m.math("MULTIPLY", netz, .38), m.math("ADD", m.math("MULTIPLY", m.noise(tc, 60 * skala, 3, .5), .35), m.math("MULTIPLY", fein, .25)))
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .30; bu.inputs["Distance"].default_value = .00045 if not glied else .0009
    m.l(m.math("MULTIPLY", h, m.math("SUBTRACT", 1, G)), bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


def augen(Z):
    """Facettenaugen als echte Linsen: kleine Kuppeln, gleichmäßig auf beide Augen gepackt; ein Netz in den Achsen des Kopfteils (x Seite, y vorne, z oben)"""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=1); o = bpy.context.object; k = np.array([x.co for x in o.data.vertices]); f = np.array([p.vertices for p in o.data.polygons]); bpy.data.objects.remove(o)
    V, F = [], []
    for sd in (-1, 1):                                        # genau über den Augen aus nah.kopf
        mi, r, R = nah.AUGE_M * [sd, 1, 1] * nah.M, nah.AUGE_R * nah.M * 1.03, nah.auge_dreh(sd)
        N = 900; i = np.arange(N) + .5; ph = np.arccos(1 - 2 * i / N); th = np.pi * (1 + 5 ** .5) * i
        q = np.stack([np.sin(ph) * np.cos(th), np.sin(ph) * np.sin(th), np.cos(ph)], 1)
        ort = q * r; nr = q / r; nr /= np.linalg.norm(nr, axis=1, keepdims=True); gr = np.sqrt(4 * np.pi / N) * np.cbrt(np.prod(r)) * .60
        for p in [k * r * .985] + [ort[a] - nr[a] * gr * .55 + k * gr for a in range(N)]:
            F.append(f[:, ::-1] + sum(len(x) for x in V)); V.append((p @ R.T + mi)[:, [0, 2, 1]])
    m = Mat("linse"); m.b.inputs["Base Color"].default_value = (.0035, .0028, .0030, 1); m.b.inputs["Roughness"].default_value = .32
    e = bpy.data.meshes.new("linsen"); e.from_pydata(np.concatenate(V).tolist(), [], np.concatenate(F).tolist()); e.polygons.foreach_set("use_smooth", np.ones(len(e.polygons), bool)); e.materials.append(m.m)
    return e


def ameise(Z, DE, ort, kurs, G=1.0, takt=0, korn=None, heben=0.0, fuehler=0.0, saat=0, neig=0.0, dreh=0.0):
    """stehende Arbeiterin; takt 1/-1 = Dreifuß vorn/hinten, korn = Größe des getragenen Korns, heben = Kopf und Brust angehoben"""
    r = np.random.default_rng(saat)
    a = math.radians(kurs); f0 = np.array([math.cos(a), math.sin(a), 0.]); s = np.array([math.sin(a), -math.cos(a), 0.])
    o = np.array([*ort, 0.]); HIP = [(.0165, -.020, .040), (.020, -.019, .005), (.019, -.018, -.024)]
    FUSS = [(.108, .128), (.150, .000), (.115, -.205)]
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
    b = o.copy(); b[2] = fu[:, 2].mean() + (.074 + .10 * heben) * G
    boden = float(DE(DE.leib, *(o - f0 * .17 * G)[:2]))
    # Kopf hängt am Hals: neig = Gesicht nach unten vorne (Grad), dreh = zur Seite
    ng, dr = math.radians(neig + 3), math.radians(dreh); fd = f * math.cos(dr) + s * math.sin(dr)
    kf = nrm(fd * math.cos(ng) - u * math.sin(ng)); ka = nrm(fd * math.sin(ng) + u * math.cos(ng))
    H = b + (f * .068 + u * .006) * G + kf * .047 * G
    L = b - f0 * .168 * G; L[2] = max(b[2] - .018 * G, boden + .040 * G)
    gel = []
    for k in range(6):
        sd, p = (-1 if k < 3 else 1), k % 3
        h = b + (s * sd * HIP[p][0] + u * HIP[p][1] + f * HIP[p][2]) * G
        m = (h + fu[k]) * .5; m[2] = b[2] + (.055 if p < 2 else .060) * G
        gel += [h, m, fu[k]]
    ks = np.cross(kf, ka)
    for sd in (-1, 1):                                        # Schaft seitlich nach oben; die Geißel knickt am Ellbogen nach vorn unten, eine tastet höher
        w = fuehler * sd + r.normal(0, .05); hoeh = .62 + .38 * sd
        an = H + (ks * sd * .0165 + ka * .0245 + kf * .0165) * G
        kn = an + nrm(ks * sd * (.80 + .10 * w) + ka * (.30 + .28 * hoeh) - kf * (.34 - .26 * hoeh)) * .100 * G
        sp = kn + nrm(ks * sd * (.30 - .22 * hoeh) + ka * (.62 - .05 * hoeh) + kf * (.62 + .25 * hoeh)) * .128 * G
        gel += [an, kn, sp]
    e = lambda v: np.array([v], float)
    t = dict(art="A", g=G, kopf=e(H), brust=e(b), leib=e(L), auf=e(u), vor=e(f), kopfvor=e(kf), kopfauf=e(ka), gelenke=np.array(gel)[None], luft=np.zeros((1, 1)))
    if korn:
        t["kiefer"] = .52
    for n, l in tier.ameise_teile(t):
        o_ = Z.setze(n, l)
        if n == "KopfA":
            x = bpy.data.objects.new("linsen", LINSEN); sc.collection.objects.link(x); x.parent = o_
    if korn:
        ko = korn_form(int(os.environ.get("AE_KORN", "5")), True, 1.0, fein=6, mat=korn_mat("getragen", farben=[(.86, .70, .50), (.92, .80, .62)], rau=.28, glas=.85))
        ko.location = H + (kf * (.092 + korn * .12) - ka * .002) * G
        ko.scale = [korn * G] * 3; ko.rotation_euler = (.4, .9, 2.1)
    return H


def streu():
    """Waldstreu: braune Fichtennadeln und kleine Blattfetzen, wie sie unter Fichten überall liegen"""
    r = np.random.default_rng(21); m = Mat("nadel"); zu = m.n("ShaderNodeObjectInfo").outputs["Random"]; tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    col = m.mix(m.noise(tc, 9, 5, .7), m.ramp(zu, [(0, (.090, .042, .018)), (.45, (.170, .085, .036)), (.8, (.230, .135, .062)), (1, (.075, .070, .026))]), (.035, .020, .011))
    m.l(col, m.b.inputs["Base Color"]); m.b.inputs["Roughness"].default_value = .48
    u = np.linspace(0, 1, 40); seg = 14; w = np.linspace(0, 2 * np.pi, seg, endpoint=False); formen = []
    for k in range(6):
        L = r.uniform(1.0, 1.7); bi = r.uniform(.03, .14); ra = .026 * np.minimum(1, np.minimum(u / .05 + .35, (1 - u) / .10 + .02))
        c = np.stack([(u - .5) * L, bi * np.sin(np.pi * u) + .012 * np.sin(u * 23 + k), .010 * np.sin(u * 17)], 1)
        ka = 1 + .16 * np.cos(4 * w)                                     # vierkantig mit weichen Kanten
        v = c[:, None] + np.stack([0 * w[None] * ra[:, None], np.cos(w) * ka * ra[:, None], np.sin(w) * ka * ra[:, None] * .8], -1)
        i, j = np.meshgrid(np.arange(39), np.arange(seg), indexing="ij"); p, q = i * seg + j, i * seg + (j + 1) % seg
        me = bpy.data.meshes.new("nadel"); me.from_pydata(v.reshape(-1, 3).tolist(), [], np.stack([p, q, q + seg, p + seg], -1).reshape(-1, 4).tolist()); me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool)); me.materials.append(m.m); formen.append(me)
    orte = [(-.95, .40, 165, .8), (.75, .95, -20, 1), (1.5, .75, 40, 1), (-1.5, 1.2, 10, 1), (.70, -.30, -12, .5)]
    orte += [(r.uniform(-5, 5), r.uniform(1.4, 7), r.uniform(0, 180), 1) for _ in range(110)]
    for k, (x, y, dr, gr) in enumerate(orte):
        o = bpy.data.objects.new("nadel", formen[k % 6]); sc.collection.objects.link(o); d = np.array([math.cos(math.radians(dr)), math.sin(math.radians(dr))]) * .4 * gr
        z0, z1 = float(hoch(x - d[0], y - d[1])), float(hoch(x + d[0], y + d[1])); zm = max((z0 + z1) / 2, float(hoch(x, y))) + .03 * gr
        if abs(z1 - z0) > .5:                                            # am Trichter oder an der steilen Kante: nichts in die Luft stellen
            continue
        o.matrix_world = Matrix.Translation((x, y, zm)) @ Matrix.Rotation(math.radians(dr), 4, "Z") @ Matrix.Rotation(-math.atan2(z1 - z0, .8 * gr), 4, "Y") @ Matrix.Rotation(r.uniform(-.6, .6), 4, "X") @ Matrix.Scale(gr, 4)


def moos_nah():
    """scharfe Moospolster links und rechts neben der Ameise"""
    r = np.random.default_rng(14); mm = natur.lade("moss_01", [x + "_LOD0" for x in "abcdefgh"], natur.scan_mat("moss_01", 0, .20, .70, .42, (.85, 1.0, .55)), 0)
    for (cx, cy, ra, n, *g_) in ((-.62, .50, .20, 16), (.98, .42, .24, 60, 1.7), (.66, 1.0, .25, 40, 2.2), (-1.3, .30, .42, 26), (1.32, .17, .30, 60), (-.75, -.62, .22, 8), (.15, 1.15, .5, 16), (1.0, 1.9, .9, 34), (-1.2, 1.9, .8, 26), (.2, 3.0, 1.2, 34)):
        for i in range(n):
            me, gr = mm[r.integers(len(mm))]; a, d = r.random() * 6.28, ra * math.sqrt(r.random()); x, y = cx + d * math.cos(a), cy + d * math.sin(a)
            o = bpy.data.objects.new("moos", me); sc.collection.objects.link(o)
            o.matrix_world = Matrix.Translation((x, y, float(hoch(x, y)) - .02)) @ Matrix.Rotation(r.random() * 6.28, 4, "Z") @ Matrix.Rotation(r.normal(0, .25), 4, "X") @ Matrix.Scale(r.uniform(.18, .40) * (g_[0] if g_ else 1) / gr, 4)


def licht():
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    nt = w.node_tree; bg = next(n for n in nt.nodes if n.type == "BACKGROUND")
    # Fichtenwald im Gegenlicht (Poly Haven, CC0): im Unscharfen werden aus den Lücken zwischen den Stämmen Lichtscheiben
    env = nt.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(os.path.join(QU, "forest_slope.hdr"))
    mp, tc = nt.nodes.new("ShaderNodeMapping"), nt.nodes.new("ShaderNodeTexCoord"); mp.inputs["Rotation"].default_value = (0, 0, math.radians(float(os.environ.get("AE_DREH", "250"))))
    nt.links.new(tc.outputs["Generated"], mp.inputs[0]); nt.links.new(mp.outputs[0], env.inputs[0])
    lp, warm = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeMix"); warm.data_type, warm.blend_type = "RGBA", "MULTIPLY"; warm.inputs[0].default_value = 1
    nt.links.new(env.outputs[0], warm.inputs[6]); warm.inputs[7].default_value = (1.0, .84, .60, 1); nt.links.new(warm.outputs[2], bg.inputs[0])
    mr = nt.nodes.new("ShaderNodeMapRange"); mr.inputs["To Min"].default_value, mr.inputs["To Max"].default_value = .55, float(os.environ.get("AE_WALD", "1.15"))
    nt.links.new(lp.outputs["Is Camera Ray"], mr.inputs["Value"]); nt.links.new(mr.outputs[0], bg.inputs[1])
    for n, ort, kraft, gr, farbe, ziel in (("lampe", (-6, 8, 7), 150000, .6, (1, .70, .40), None), ("saum", (8, 6, 4.5), 60000, .5, (1, .80, .55), None),
                                           ("fenster", (3.2, -5.5, 6.5), 480, (3.2, 2.0), (.92, .95, 1), None), ("streifen", (-5, -4.5, 3.5), 330, (.7, 4.5), (1, .86, .70), None), ("oben", (0, 1.5, 7), 170, (4, 1.0), (.80, .90, 1), None), ("gruen", (5, 7, 5), 220, (3, 3), (.55, 1, .62), None)):
        if isinstance(gr, tuple):
            l = bpy.data.lights.new(n, "AREA"); l.shape, l.size, l.size_y = "RECTANGLE", *gr; l.energy, l.color = kraft, farbe
        else:                                                 # enger Lichtkegel: der Hintergrund bleibt dunkel, dort steht der Schriftzug
            l = bpy.data.lights.new(n, "SPOT"); l.energy, l.shadow_soft_size, l.color = kraft, gr, farbe; l.spot_size, l.spot_blend = math.radians(19), 1
        o = bpy.data.objects.new(n, l); o.location = ort; o.rotation_euler = (Vector((0, 0, .6)) - o.location).to_track_quat("-Z", "Y").to_euler()
        o.visible_camera = False; sc.collection.objects.link(o)


def gruen():
    """Moos und Kräuter weiter hinten, unscharf"""
    r = np.random.default_rng(3)
    mm = natur.lade("moss_01", [x + "_LOD0" for x in "abcdefgh"], natur.scan_mat("moss_01", 0, .22, .68, .55, (.85, 1.0, .55)), 0)
    kr = natur.lade("weed_plant_02", [x + "_LOD0" for x in "abcde"], natur.scan_mat("weed_plant_02", 0, .35))
    print("moos", len(mm), "kraut", len(kr), flush=True)
    for L, n, g0, g1, y0, y1 in ((mm, 260, .8, 1.7, 2.6, 13), (kr, 3, 3.0, 4.5, 9, 14)):
        for i in range(n if L else 0):
            me, gr = L[r.integers(len(L))]
            x, y = r.uniform(-9, 9), r.uniform(y0, y1)
            o = bpy.data.objects.new("gruen", me); sc.collection.objects.link(o)
            o.matrix_world = Matrix.Translation((x, y, float(hoch(x, y)) - .05)) @ Matrix.Rotation(r.random() * 6.28, 4, "Z") @ Matrix.Scale(r.uniform(g0, g1) / gr, 4)


#            Kamera-Ort            Blickpunkt           Bildbreite in Grad
KAMERA = {"auge": ((.22, -1.35, .80), (.075, -.10, .715), 8),
          "kopf": ((.30, -1.35, .76), (.03, -.05, .700), 19),
          "breit": ((.30, -1.35, .76), (.030, -.05, .728), 21.5),
          "sehrbreit": ((.30, -1.35, .76), (.130, -.05, .705), 36),
          "quer": ((.30, -1.35, .76), (.165, -.05, .705), 27),
          "hoch": ((.30, -1.35, .76), (.030, -.05, .735), 16.5)}

licht()
E = erde()
g = np.arange(-3, 3, .014); gitter_mesh("nah", g, g, E)
wx = np.arange(-40, 40, .16); X, Y = np.meshgrid(wx, wx); gitter_mesh("fern", wx, wx, E, loch=((np.abs(X) < 2.7) & (np.abs(Y) < 2.7)) * .8)
v = float(os.environ.get("AE_MENGE", "1"))
n = sand((0, 0), 2.1, int(260000 * v), .010, .045, 1) + sand((0, 0), 2.6, int(9000 * v), .035, .085, 2, lambda x, y: (np.hypot(x, y) > .16) * 1.0)
n += sand((0, 1.5), 7, int(160000 * v), .016, .07, 3) + sand((0, 2), 8, 900, .10, .26, 4, lambda x, y: (np.hypot(x, y) > 2.2) * 1.0)
n += sand((0, .1), 1.3, int(420000 * v), .0025, .010, 5)      # Staub und feinste Krümel zwischen den Brocken
fasern((0, .9), 4, 110, 6); streu()
print("Körner", n, "Höhe", hoch(0, 0), hoch(.3, -.7), flush=True)
gruen()
DE = Decke(); Z = tier.Zoo(sc.collection)
Z.pan, Z.panL = chitin("chitin", False), chitin("chitin_glied", True, .05)
Z.ha = tier.haar_mat(col=(.085, .058, .034)); LINSEN = augen(Z)
for n_ in ("KopfA", "BrustA", "LeibA", "Stiel", "Schenkel", "Schiene", "Fuss", "Schaft", "Geissel", "Kiefer"):
    r_ = Z.teil(n_)[1].attributes["radius"]; w_ = np.empty(len(r_.data), np.float32); r_.data.foreach_get("value", w_); w_ *= .42
    if n_ in ("LeibA", "BrustA"):                              # nur wenige Härchen: sonst wird der blanke Hinterleib zu braunem Filz
        w_ = w_.reshape(-1, 5); w_[np.random.default_rng(3).random(len(w_)) > np.where(w_[:, 0] > .00009, 1, .22)] = 0
    r_.data.foreach_set("value", w_.ravel())
def kiefer_nah():
    """Kiefer für die Nahaufnahme: rotbraun, zur Kaukante dunkel"""
    me = Z.teil("Kiefer")[0]
    m = Mat("kiefer"); tc = m.n("ShaderNodeTexCoord").outputs["Object"]; mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, .16); m.l(tc, mp.inputs[0])
    z = m.n("ShaderNodeSeparateXYZ"); m.l(tc, z.inputs[0]); rief = m.noise(mp.outputs[0], 34, 4, .65)
    m.l(m.mix(m.math("MULTIPLY", rief, .5), m.ramp(z.outputs[2], [(.05, (.034, .0135, .0060)), (.55, (.026, .0090, .0040)), (.92, (.005, .0025, .0018))]), (.012, .005, .003)), m.b.inputs["Base Color"])
    m.l(m.math("ADD", .36, m.math("MULTIPLY", rief, .25)), m.b.inputs["Roughness"]); m.b.inputs["Specular IOR Level"].default_value = .3
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .4; bu.inputs["Distance"].default_value = .003; m.l(rief, bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    me.materials.clear(); me.materials.append(m.m)


kiefer_nah()
VORHER = set(sc.collection.objects)
KOPF = ameise(Z, DE, (0, 0), float(os.environ.get("AE_KURS", "-58")), 1.0, 1, korn=.046, heben=.36, fuehler=.3, saat=1, neig=float(os.environ.get("AE_NEIG", "55")), dreh=16)
HELD = set(sc.collection.objects) - VORHER
if WAHL != "kopf":
    for i, (ort, kurs, takt) in enumerate((((.86, .34), -112, -1), ((-1.0, .62), -40, 1), ((1.7, .5), 215, 1))):
        ameise(Z, DE, ort, kurs, 1.0, takt, saat=20 + i, neig=40)

moos_nah()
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
# zweites Bild: nur die Hauptameise, durchsichtig, damit der Schriftzug hinter ihr stehen kann
for o in sc.collection.objects:
    if o.type in ("MESH", "CURVES") and o not in HELD:
        o.hide_render = True
sc.render.film_transparent = True; c.samples, c.use_denoising, c.max_bounces = 24, False, 0
f.file_format, f.color_depth, f.color_mode = "PNG", "8", "RGBA"; sc.render.filepath = ZIEL[:-4] + "_held.png"
bpy.ops.render.render(write_still=True)
import cv2

import entwickeln
cv2.imwrite(ZIEL[:-4] + ".jpg", entwickeln.bild(entwickeln.lesen(ZIEL), 1, .84, .35)[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 97])
