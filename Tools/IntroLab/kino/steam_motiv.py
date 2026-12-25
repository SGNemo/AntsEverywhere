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
os.environ.setdefault("AE_SCAN_OHNE", "Schenkel,Schiene,Fuss,Schaft,Geissel"); os.environ.setdefault("AE_SCHAFT", "1.06")      # Prüfer: Kopf und Brust aus dem Scan, Glieder aus nah.py wirken am echtesten
bpy.ops.wm.read_factory_settings(use_empty=True)
import nah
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


_ta = np.zeros(3)          # hier gibt es kein Reagenzglas, film3d.sand fragt trotzdem nach dessen Lage


def am_glas(x, z):
    return np.full(np.shape(x), 9.0), np.zeros(np.shape(x), bool)


def im_blick(p, r, weit=1.15):
    return np.hypot(p[:, 0] - LOCH[0], p[:, 1] - LOCH[1]) > LOCH[2] * .93


# Boden- und Körnerbau stammt aus dem Film; film3d.py läuft beim Einlesen los, darum nur die Funktionen übernehmen
NIMM = {"gitter_mesh", "tex", "erde", "streuen", "korn_form", "korn_mat", "Decke", "sand", "fasern"}
_q = ast.parse(open(os.path.join(HIER, "film3d.py"), encoding="utf-8").read())
_q = ast.parse(ast.unparse(_q).replace("6 if g1 > 0.1 else 5", "6").replace("0.0011 *", "0.0005 *").replace("0.05 * np.sin(j", "0.016 * np.sin(j"))          # auch die kleinen Krumen fein auflösen, sie liegen hier dicht vor der Kamera
exec(compile(ast.Module([k for k in _q.body if isinstance(k, (ast.FunctionDef, ast.ClassDef)) and k.name in NIMM], []), "film3d.py", "exec"))
_korn_film = korn_form


def korn_form(saat, eckig, lang, mat, fein=4):
    """eckige Körner für die Nähe: Bruchflächen mit abgeriebenen Kanten, flachen Muschelbrüchen und Grübchen statt glatter Flächen wie aus Papier gefaltet"""
    if not eckig:
        return _korn_film(saat, eckig, lang, mat)
    r = np.random.default_rng(saat); bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=fein, radius=1); o = bpy.context.object; me = o.data; n = len(me.vertices)
    v = np.empty(n * 3, np.float32); me.vertices.foreach_get("co", v); e = nrm(v.reshape(-1, 3))
    fl = nrm(r.normal(size=(24, 3))); ab = r.uniform(.68, 1.0, 24); c = np.maximum(e @ fl.T, 1e-3) / ab
    ex = 260; rad = ((c ** ex).sum(1) + .90 ** ex) ** (-1 / ex)                                       # Bruchflächen, weich verschnitten
    for k, a_, br in ((7, -.05, 7), (26, -.030, 45), (60, .012, 60), (240, -.012, 260), (900, .005, 1100)):
        m_ = nrm(r.normal(size=(k, 3))); rad = rad + a_ * (np.exp(-((e[:, None] - m_[None]) ** 2).sum(-1) * br) * r.uniform(.3, 1, k)).sum(1)
    me.vertices.foreach_set("co", (e * rad[:, None] * [lang * .44, .44, .37]).astype(np.float32).ravel()); me.update()
    me.polygons.foreach_set("use_smooth", np.full(len(me.polygons), fein > 3)); me.materials.append(mat)      # feinster Sand: harte Kanten glitzern
    return o


_korn_mat = korn_mat


def quarz_mat(name, rost=.5, klar=.80, erde=.50, hell=0., rauh=1.1):
    """Quarzkorn: trübe durchscheinend mit Schlieren im Innern, Bruchflächen mal blank, mal abgeschliffen, Eisenflecken und anhaftender Erdstaub"""
    m = Mat(name); zu = m.n("ShaderNodeObjectInfo").outputs["Random"]; tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    ve = m.n("ShaderNodeVectorMath", operation="ADD"); m.l(tc, ve.inputs[0]); cb = m.n("ShaderNodeCombineXYZ"); m.l(m.math("MULTIPLY", zu, 40), cb.inputs[0]); m.l(cb.outputs[0], ve.inputs[1]); t = ve.outputs[0]
    schl, eis, fein, st = m.noise(t, 3.2, 6, .72), m.noise(t, 2.1, 7, .70), m.noise(t, 26, 5, .75), m.noise(t, 6.5, 8, .78)
    c = m.ramp(schl, [(.30, (.20, .145, .085)), (.48, (.44, .34, .22)), (.62, (.66, .56, .42)), (.75, (.82, .76, .65))])
    c = m.mix(m.math("MULTIPLY", m.math("SUBTRACT", eis, .47, clamp=True), 9 * rost, clamp=True), c, (.30, .125, .038))
    c = m.mix(m.math("MULTIPLY", m.math("SUBTRACT", fein, .60, clamp=True), 5, clamp=True), c, (.20, .14, .09))
    c = m.mix(hell, c, (.93, .88, .78))
    staub = m.math("MULTIPLY", m.math("SUBTRACT", st, erde, clamp=True), 14, clamp=True)
    c = m.mix(staub, c, (.115, .075, .045)); m.l(c, m.b.inputs["Base Color"])
    ra = m.math("ADD", .07, m.math("MULTIPLY", m.math("SUBTRACT", m.noise(t, 4.4, 5, .7), .30, clamp=True), rauh)); m.l(m.math("ADD", ra, m.math("MULTIPLY", staub, .5), clamp=True), m.b.inputs["Roughness"])
    m.l(m.math("MULTIPLY", m.math("SUBTRACT", 1, staub), m.math("MULTIPLY", m.math("ADD", .55, schl), klar)), m.b.inputs["Transmission Weight"]); m.b.inputs["IOR"].default_value = 1.54
    m.b.inputs["Subsurface Weight"].default_value = .06; m.b.inputs["Subsurface Radius"].default_value = (.9, .8, .65); m.b.inputs["Subsurface Scale"].default_value = .02
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .55; bu.inputs["Distance"].default_value = .06
    m.l(m.math("ADD", m.noise(t, 11, 8, .72), m.math("MULTIPLY", staub, .35)), bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


def korn_mat(name, **kw):
    return quarz_mat(name, *((.22, 1.45, .58, .50, .22) if name == "getragen" else ())) if name in ("quarz", "getragen") else _korn_mat(name, **kw)


SAND = [("quarz", dict(farben=[(.40, .32, .23), (.46, .38, .29), (.34, .25, .16), (.44, .38, .31)], rau=.30, glas=.75), True, 1.2, .045),
        ("ocker", dict(farben=[(.15, .085, .042), (.27, .18, .10), (.10, .058, .030), (.33, .25, .17)], rau=.85), True, 1.25, .10),
        ("dunkel", dict(farben=[(.045, .038, .034), (.09, .078, .07), (.15, .13, .115)], rau=.6), True, 1.3, .10),
        ("erde1", None, False, 1.1, .42), ("erde2", None, False, 1.35, .335)]


def frei(p):
    """Sieht die Kamera den Punkt oder liegt Erde davor?"""
    c = np.array(KAMERA[WAHL][0]); w = np.linspace(.01, .75, 160)[:, None]; s = p + (c - p) * w
    return float(np.min(s[:, 2] - obenauf(s[:, 0], s[:, 1])))


_CO, _SI = np.cos(np.arange(8) * np.pi / 4), np.sin(np.arange(8) * np.pi / 4)


def tritt(q, b0, belegt=()):
    """Trittstelle nahe q: Kuppe, die man sieht, samt dem Unterschenkel darüber"""
    best = None
    for dx in np.arange(-.075, .076, .0125):
        for dy in np.arange(-.075, .076, .0125):
            p = np.array([q[0] + dx, q[1] + dy, 0.]); z = obenauf(p[0] + np.linspace(-.006, .006, 5), np.full(5, p[1])); p[2] = z.max(); ring = obenauf(p[0] + .022 * _CO, p[1] + .022 * _SI); inn = nrm(b0 - p) * [1, 1, 0]
            m = min(frei(p + [0, 0, .006]), frei(p + inn * .035 + [0, 0, .030]), .008); kosten = np.hypot(dx, dy) - 55 * m * (1 if m < 0 else .5) - .35 * (p[2] - .60) + 1.1 * float(np.mean(np.abs(ring - p[2]))) + sum(3 * max(0, .10 - np.hypot(*(p[:2] - f_[:2]))) for f_ in belegt)
            if best is None or kosten < best[0]:
                best = (kosten, p)
    return best[1]


def aufsetzen(teile):
    """Fußglieder legen sich in ganzer Länge auf die Erde: Netz und Härchen jedes Fußes werden hinten auf die Oberkante gebogen"""
    for o in teile:
        ket = [o] + list(o.children); M = np.array(o.matrix_world); Mi = np.linalg.inv(M); R0, t0 = M[:3, :3], M[:3, 3]; pu = {}
        for x in ket:
            x.data = x.data.copy(); d = x.data.vertices if x.type == "MESH" else x.data.points; n = len(d); v = np.empty(n * 3, np.float32)
            (d.foreach_get("co", v) if x.type == "MESH" else x.data.attributes["position"].data.foreach_get("vector", v)); pu[x] = v.reshape(-1, 3) @ R0.T + t0
        a = t0; V = pu[o]; ach = nrm(R0 @ np.array([0, 1., 0])); L = float(((V - a) @ ach).max()); h = ach * [1, 1, 0]; lh = np.linalg.norm(h)
        u = np.linspace(0, 1.02, 60); mitte = np.array([V[np.abs((V - a) @ ach / L - i) < .03].mean(0) if (np.abs((V - a) @ ach / L - i) < .03).any() else [np.nan] * 3 for i in u]); ok = ~np.isnan(mitte[:, 0]); mitte = np.stack([np.interp(u, u[ok], mitte[ok, k]) for k in range(3)], 1)
        bo = np.max([obenauf(mitte[:, 0] + e, mitte[:, 1]) for e in (-.003, 0, .003)], 0); hin = u > .60; pol = np.polyfit(u[hin], bo[hin], 1); steil = .38 * L * lh; pol[0] = np.clip(pol[0], -steil, steil); lin = np.polyval([pol[0], 0], u); lin += np.mean((bo - lin)[hin]); lin += np.maximum(0, np.quantile((bo - lin)[hin], .70)); ra = .0042 * (1 - .35 * u)
        s_ = np.clip((u - .42) / .30, 0, 1); s_ = s_ * s_ * (3 - 2 * s_); dz = (lin + ra * .95 - mitte[:, 2]) * s_
        for x in ket:
            w = pu[x]; uu = np.clip((w - a) @ ach / L, 0, 1.02); w = w + np.stack([0 * uu, 0 * uu, np.interp(uu, u, dz)], 1); w = ((w - t0) @ Mi[:3, :3].T).astype(np.float32).ravel()
            (x.data.vertices.foreach_set("co", w) if x.type == "MESH" else x.data.attributes["position"].data.foreach_set("vector", w)); x.data.update() if x.type == "MESH" else x.data.update_tag()
        print("Fuß", np.round(mitte[-1], 3), "Senkung %.3f" % dz[-1], flush=True)


def ameise(Z, DE, ort, kurs, G=1.0, takt=0, korn=None, heben=0.0, fuehler=0.0, saat=0, neig=0.0, dreh=0.0):
    """stehende Arbeiterin; takt 1/-1 = Dreifuß vorn/hinten, korn = Größe des getragenen Korns, heben = Kopf und Brust angehoben"""
    r = np.random.default_rng(saat)
    a = math.radians(kurs); f0 = np.array([math.cos(a), math.sin(a), 0.]); s = np.array([math.sin(a), -math.cos(a), 0.])
    o = np.array([*ort, 0.]); HIP = [(.0165, -.020, .040), (.020, -.019, .005), (.019, -.018, -.024)]
    FUSS = [(.108, .128), (.150, .000), (.115, -.205)]
    fu = []
    for k in range(6):
        sd, p = (-1 if k < 3 else 1), k % 3
        v = .045 * takt * (1 if (k in (0, 2, 4)) else -1) + r.normal(0, .008)
        q = o + s * sd * (FUSS[p][0] + r.normal(0, .018)) * G + f0 * (FUSS[p][1] + v) * G
        q[2] = float(DE(DE.fuss, q[0], q[1])) + .003 * G
        if saat == 1 and k == 2:                                   # sonst steht dieses Bein genau hinter dem Korn und sieht aus wie dessen Stiel
            q[0] += (.060 if korn else .078) * G; q[2] = float(DE(DE.fuss, q[0], q[1])) + .003 * G
        if G == 1 and np.hypot(*(q[:2] - o[:2])) < .5 and np.hypot(*o[:2]) < .1:      # Hauptdarstellerin steht mit den Krallen auf Kuppen, nicht dahinter
            q = tritt(q, o, fu)
        fu.append(q)
    fu = np.array(fu)
    vorn, hint = fu[[0, 3]].mean(0), fu[[2, 5]].mean(0)
    f = nrm(vorn - hint); f = nrm(f * .6 + f0 * .4 + np.array([0, 0, heben]))
    u = nrm(np.array([0, 0, 1.]) - f * f[2]); s = np.cross(f, u)
    b = o.copy(); b[2] = fu[:, 2].mean() + (.074 + (.045 if saat == 1 else .10) * heben) * G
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
        kn = an + nrm(ks * sd * (.70 + .10 * w) + ka * (((.40 if sd < 0 else .26) if saat == 1 else (.96 if sd < 0 else .66)) + .05 * hoeh) + kf * (.14 if saat == 1 else .40)) * .100 * G
        sp = kn + (nrm(-ks * .84 + ka * (.62 if saat == 1 else .36) + kf * (.10 if saat == 1 else .36)) if sd < 0 else nrm(ks * .80 - ka * (.10 if saat == 1 else .46) + kf * (.02 if saat == 1 else .20))) * .128 * G      # beide Geißeln quer zur Kamera, sonst sieht man nur einen Stummel
        gel += [an, kn, sp]
    e = lambda v: np.array([v], float)
    t = dict(art="A", g=G, kopf=e(H), brust=e(b), leib=e(L), auf=e(u), vor=e(f), kopfvor=e(kf), kopfauf=e(ka), gelenke=np.array(gel)[None], luft=np.zeros((1, 1)))
    t["kiefer" if korn else "spalt"] = .42 if korn else float(os.environ.get("AE_KIEFER", ".022" if os.environ.get("AE_SCAN", "1") != "0" else ".065")) if saat == 1 else 0.      # Spalt: Zähne und Trennfuge lesbar
    for n, l in tier.ameise_teile(t):
        Z.setze(n, l)
    if korn:
        ko = korn_form(int(os.environ.get("AE_KORN", "5")), True, 1.0, fein=6, mat=korn_mat("getragen", farben=[(.86, .70, .50), (.92, .80, .62)], rau=.28, glas=.85))
        ko.location = H + (kf * (.0655 + korn * .12) - ka * .0105) * G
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


def laub(l, dichte):
    """Himmel durch Blätter statt Studiolampe: in den Spiegelungen fleckig, mit weichem Rand"""
    l.use_nodes = True; nt = l.node_tree; em = next(x for x in nt.nodes if x.type == "EMISSION")
    def neu(art, **k):
        x = nt.nodes.new(art)
        for a, b in k.items():
            setattr(x, a, b)
        return x
    ge = neu("ShaderNodeNewGeometry"); no = neu("ShaderNodeTexNoise"); no.inputs["Scale"].default_value, no.inputs["Detail"].default_value, no.inputs["Roughness"].default_value = dichte, 4, .62
    nt.links.new(ge.outputs["Parametric"], no.inputs["Vector"])
    fl = neu("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP"); fl.inputs[1].default_value, fl.inputs[2].default_value, fl.inputs[3].default_value, fl.inputs[4].default_value = .34, .68, .40, 1.75
    nt.links.new(no.outputs[0], fl.inputs[0])
    vm = neu("ShaderNodeVectorMath", operation="DISTANCE"); vm.inputs[1].default_value = (.5, .5, 0); nt.links.new(ge.outputs["Parametric"], vm.inputs[0])
    ra = neu("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP"); ra.inputs[1].default_value, ra.inputs[2].default_value, ra.inputs[3].default_value, ra.inputs[4].default_value = .22, .52, 1.25, 0
    nt.links.new(vm.outputs["Value"], ra.inputs[0])
    mu = neu("ShaderNodeMath", operation="MULTIPLY"); nt.links.new(fl.outputs[0], mu.inputs[0]); nt.links.new(ra.outputs[0], mu.inputs[1]); nt.links.new(mu.outputs[0], em.inputs["Strength"])


def licht():
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    nt = w.node_tree; bg = next(n for n in nt.nodes if n.type == "BACKGROUND")
    # Fichtenwald im Gegenlicht (Poly Haven, CC0): im Unscharfen werden aus den Lücken zwischen den Stämmen Lichtscheiben
    env = nt.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(os.path.join(QU, "forest_slope.hdr"))
    mp, tc = nt.nodes.new("ShaderNodeMapping"), nt.nodes.new("ShaderNodeTexCoord"); mp.inputs["Rotation"].default_value = (0, 0, math.radians(float(os.environ.get("AE_DREH", "250"))))
    nt.links.new(tc.outputs["Generated"], mp.inputs[0]); nt.links.new(mp.outputs[0], env.inputs[0])
    lp, warm = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeMix"); warm.data_type, warm.blend_type = "RGBA", "MULTIPLY"; warm.inputs[0].default_value = 1
    nt.links.new(env.outputs[0], warm.inputs[6]); warm.inputs[7].default_value = (1.0, .84, .60, 1); nt.links.new(warm.outputs[2], bg.inputs[0])
    mr = nt.nodes.new("ShaderNodeMapRange"); mr.inputs["To Min"].default_value, mr.inputs["To Max"].default_value = float(os.environ.get("AE_UMGEBUNG", ".36")), float(os.environ.get("AE_WALD", "1.15"))
    nt.links.new(lp.outputs["Is Camera Ray"], mr.inputs["Value"]); nt.links.new(mr.outputs[0], bg.inputs[1])
    for n, ort, kraft, gr, farbe, ziel in (("lampe", (-6, 8, 7), float(os.environ.get("AE_LAMPE", "42000")), 1.10, (1, .70, .40), None), ("saum", (8, 6, 4.5), float(os.environ.get("AE_SAUM", "3000")), .90, (1, .80, .55), None),
                                           ("fenster", (3.2, -5.5, 6.5), float(os.environ.get("AE_FENSTERLICHT", "700")), (.42, .30), (1, .95, .88), None), ("streifen", (-2.5, -4.8, 1.7), float(os.environ.get("AE_STREIFEN", "70")), (1.1, .7), (1, .88, .74), None), ("boden", (.9, -4.2, .10), float(os.environ.get("AE_BODEN", "170")), (3.4, .9), (1, .78, .56), None), ("oben", (0, 1.5, 7), float(os.environ.get("AE_OBEN", "15")), (4, 1.0), (.96, .97, 1), None), ("gruen", (5, 7, 5), float(os.environ.get("AE_GRUEN", "35")), (3, 3), (.90, 1, .82), None)):
        if isinstance(gr, tuple):
            l = bpy.data.lights.new(n, "AREA"); l.shape, l.size, l.size_y = "RECTANGLE", *gr; l.energy, l.color = kraft, farbe
            if n in ("fenster", "streifen"):
                laub(l, 2.6 if n == "fenster" else 2.0)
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
          "auge2": ((.30, -1.35, .76), (.074, -.041, .739), 4),
          "mund": ((.30, -1.35, .76), (.046, -.047, .668), 5),
          "kopf": ((.30, -1.35, .76), (.03, -.05, .700), 19),
          "gesicht": ((.30, -1.35, .76), (.045, -.05, .715), 10.5),
          "breit": ((.30, -1.35, .76), (.030, -.05, .728), 21.5),
          "sehrbreit": ((.30, -1.35, .76), (.130, -.05, .705), 36),
          "quer": ((.30, -1.35, .76), (.165, -.05, .705), 27),
          "hoch": ((.30, -1.35, .76), (.030, -.05, .735), 16.5)}
KAMERA = {k: ((a[0], a[1], a[2] + .024), (b[0], b[1], b[2] + .012), w) for k, (a, b, w) in KAMERA.items()}       # die Ameise steht auf Erdklumpen

licht()
E = erde()
g = np.arange(-3, 3, .014); gitter_mesh("nah", g, g, E)
wx = np.arange(-40, 40, .16); X, Y = np.meshgrid(wx, wx); gitter_mesh("fern", wx, wx, E, loch=((np.abs(X) < 2.7) & (np.abs(Y) < 2.7)) * .8)
v = float(os.environ.get("AE_MENGE", "1"))
_alle = SAND
SAND = [("erde1", None, False, 1.1, .55), ("erde2", None, False, 1.35, .45)]      # verbackene Erdklumpen, etwa so groß wie der Ameisenkopf
n = sand((0, 0), 2.6, int(7000 * v), .05, .19, 2, lambda x, y: (np.hypot(x, y) > .15) * 1.0) + sand((0, 2), 8, 1500, .12, .34, 4, lambda x, y: (np.hypot(x, y) > 2.0) * 1.0)
SAND = _alle
n += sand((0, 0), 2.1, int(150000 * v), .007, .022, 1) + sand((0, 0), 2.1, int(1500 * v), .02, .04, 6) + sand((0, 1.5), 7, int(160000 * v), .016, .07, 3)
n += sand((0, .1), 1.3, int(420000 * v), .0025, .010, 5)      # Staub und feinste Krümel zwischen den Brocken


def lagebild(cam):
    """Lage der sichtbaren Flächen aus Sicht der Kamera"""
    import OpenEXR
    vl = bpy.context.view_layer; vl.use_pass_position = True; sc.camera = cam; sc.render.engine = "CYCLES"; sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.max_bounces = 1, False, 0
    f = sc.render.image_settings; f.media_type = "MULTI_LAYER_IMAGE"; f.file_format = "OPEN_EXR_MULTILAYER"; f.color_depth = "32"; f.exr_codec = "ZIP"
    pf = ZIEL[:-4] + "_lage.exr"; sc.render.filepath = pf; bpy.ops.render.render(write_still=True)
    with OpenEXR.File(pf, separate_channels=True) as e:
        k = {a: b for t in e.parts for a, b in t.channels.items()}; n = [x for x in k if "Position" in x]; P = np.stack([k[next(x for x in n if x.endswith(a))].pixels for a in "XYZ"], -1)
    os.remove(pf); vl.use_pass_position = False; f.media_type = "IMAGE"
    return P


OBEN = None


def obenauf(x, y, gipfel=0.0):
    """Oberkante mit allem, was liegt; gipfel > 0 sucht im Umkreis die höchste Stelle und gibt (x, y, z)"""
    k = OBEN.shape[0] / 2.4; i, j = ((.25 + 1.2 - np.asarray(y)) * k).astype(int), ((np.asarray(x) - .03 + 1.2) * k).astype(int)
    if gipfel:
        w = int(gipfel * k); A_ = OBEN[i - w:i + w, j - w:j + w]; a, b = np.unravel_index(A_[..., 2].argmax(), A_.shape[:2]); return A_[a, b].astype(float)
    ok = (i >= 0) & (j >= 0) & (i < OBEN.shape[0]) & (j < OBEN.shape[0]); return np.where(ok, OBEN[np.clip(i, 0, OBEN.shape[0] - 1), np.clip(j, 0, OBEN.shape[0] - 1), 2], _hoch(x, y))


def hoehenbild(weite=2.4, px=2400, mitte=(.03, .25)):
    """von oben"""
    c = bpy.data.cameras.new("oben"); o = bpy.data.objects.new("oben", c); sc.collection.objects.link(o); c.type, c.ortho_scale, c.clip_end = "ORTHO", weite, 20; o.location = (*mitte, 6)
    sc.render.resolution_x = sc.render.resolution_y = px; P = lagebild(o); bpy.data.objects.remove(o)
    y = P[:, px // 2, 1]; P = P if y[0] > y[-1] else P[::-1]                     # erste Zeile = hinten
    return P


def blickbild(px=2600):
    """aus der Richtung der Aufnahme, ohne Unschärfe, mit etwas Rand: so bekommen auch die Flanken der Klumpen ihre Körnchen"""
    ko, zu, w = KAMERA[WAHL]; c = bpy.data.cameras.new("blick"); o = bpy.data.objects.new("blick", c); sc.collection.objects.link(o); c.clip_start, c.clip_end, c.angle = .01, 60, math.radians(max(w, 24) * 1.5)
    o.location = ko; o.rotation_euler = (Vector(zu) - Vector(ko)).to_track_quat("-Z", "Y").to_euler()
    sc.render.resolution_x = sc.render.resolution_y = px; P = lagebild(o); bpy.data.objects.remove(o)
    return P


def bestaeuben(oben=60000, blick=950000):
    """feiner Sand auf Krumen und Klumpen: verbackene Erde besteht außen aus lauter winzigen, zum Teil glitzernden Körnchen"""
    global OBEN
    r = np.random.default_rng(77); P = OBEN = hoehenbild(); z = P[..., 2]; stei = np.hypot(np.gradient(z, axis=0), np.gradient(z, axis=1)) / (2.4 / 2400)
    p = P[(stei < 1.6) & (P[..., 1] > -.8)]; p = p[im_blick(p.astype(float), .02 + 0 * p[:, 0])]; p = p[r.choice(len(p), min(oben, len(p)), replace=False)].astype(float)
    Q = blickbild().astype(float); nq = np.cross(np.gradient(Q, axis=0), np.gradient(Q, axis=1)).reshape(-1, 3); fl = np.linalg.norm(nq, axis=1); q = Q.reshape(-1, 3); nq = nrm(nq + 1e-15); nq = nq * np.sign(((np.array(KAMERA[WAHL][0]) - q) * nq).sum(1))[:, None]
    ab = np.linalg.norm(q - KAMERA[WAHL][0], axis=1); ok = (np.abs(q).sum(1) > 0) & (ab < 3.2) & (q[:, 1] < 2.0) & (fl < 4e-5); q, fl = q[ok], np.minimum(fl[ok], 8e-6)
    w_ = r.choice(len(q), min(blick, len(q)), replace=False, p=fl / fl.sum()); q = q[w_]; nn = np.concatenate([np.tile([0., 0., 1.], (len(p), 1)), nq[ok][w_]]); p = np.concatenate([p, q]); p += r.normal(0, .0006, p.shape)
    kl = r.choice(4, len(p), p=[.835, .152, .0122, .0008]); lo, hi = np.array([.0014, .0034, .0070, .0150]), np.array([.0032, .0062, .0110, .0220])      # vier Größenklassen: Staub, Feinsand, Sand, Steinchen
    g_ = r.uniform(lo[kl], hi[kl]); p += nn * (.30 * g_)[:, None]; wahl = r.choice(9, len(p), p=[.16] * 3 + [.08] * 3 + [.28 / 3] * 3)
    for i in range(9):
        name, kw = (("quarz", {}), ("ocker", SAND[1][1]), ("dunkel", SAND[2][1]))[i // 3]; j = wahl == i
        if j.any():
            streuen(korn_form(500 + i, True, 1.2, bpy.data.materials.get(name) or korn_mat(name, **kw), fein=3), p[j], g_[j], saat=900 + i)
    print("Staub", len(p), flush=True)


bpy.context.view_layer.update(); bestaeuben()
_hoch = hoch; hoch = obenauf; fasern((0, .9), 4, 110, 6); streu(); hoch = _hoch          # erst danach: auf Wurzeln und Nadeln bleibt kein Steinchen liegen
print("Körner", n, "Höhe", hoch(0, 0), hoch(.3, -.7), flush=True)
gruen()
DE = Decke(); Z = tier.Zoo(sc.collection)
# Hinterleib im Unscharfen: der sonnige Boden spiegelt sich breit darin und macht ihn beige; hier schwächer spiegeln
_leib = (Z.leib if tier.SCAN_TEILE else Z.pan).copy(); _leib.name = "chitin_leib"; Z.teil("LeibA")[0].materials[0] = _leib
for _n in _leib.node_tree.nodes:
    if _n.type == "BSDF_PRINCIPLED":
        for _l in list(_n.inputs["Specular IOR Level"].links):
            _leib.node_tree.links.remove(_l)
        _n.inputs["Specular IOR Level"].default_value = .11
# Panzer, Kiefer und Haare kommen aus tier.py, gleich wie im Film
VORHER = set(sc.collection.objects)
KOPF = ameise(Z, DE, (0, 0), float(os.environ.get("AE_KURS", "-58")), 1.0, 1, korn=float(os.environ.get("AE_KORNGROESSE", "0")) or None, heben=.36, fuehler=.3, saat=1, neig=float(os.environ.get("AE_NEIG", "55")), dreh=16)
HELD = set(sc.collection.objects) - VORHER
bpy.context.view_layer.update(); aufsetzen([o for o in HELD if o.type == 'MESH' and o.name.startswith('Fuss')])
SCHNELL = bool(os.environ.get("AE_SCHNELL"))               # nur das Tier, ohne Nachbarn, Moos und fernen Wald: zum schnellen Ansehen
if WAHL != "kopf" and not SCHNELL:
    for i, (ort, kurs, takt) in enumerate((((.86, .34), -112, -1), ((-1.0, .62), -40, 1), ((1.7, .5), 215, 1))):
        ameise(Z, DE, ort, kurs, 1.0, takt, saat=20 + i, neig=40)

if not SCHNELL:
    moos_nah()
ort, ziel, grad = KAMERA[WAHL]
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
co.location = ort; ri = Vector(ziel) - co.location; co.rotation_euler = ri.to_track_quat("-Z", "Y").to_euler()
cam.sensor_fit, cam.angle, cam.clip_start = "HORIZONTAL", math.radians(grad), .02
cam.dof.use_dof = True; cam.dof.focus_distance = (Vector(KOPF) - co.location).dot(ri.normalized()) - .035          # Schärfe zwischen Gesicht und Fühlern
# Schärfentiefe wie beim Makro: Öffnung in cm fest, unabhängig vom Bildausschnitt
oeff = float(os.environ.get("AE_OEFFNUNG", ".0235"))
cam.dof.aperture_fstop = (cam.lens / 1000) / (oeff)
cam.dof.aperture_blades = 9

if os.environ.get("AE_LAGE"):
    bpy.context.view_layer.update(); vr = ri.normalized(); fd = cam.dof.focus_distance
    from bpy_extras.object_utils import world_to_camera_view as wc
    print("KOPF", KOPF, "fokus", fd)
    for o in sorted(HELD, key=lambda o: o.name):
        if o.type == "MESH" and any(o.name.startswith(x) for x in ("Fuss", "Geissel", "Kopf", "Kiefer", "Leib", "Schaft")):
            V_ = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", V_); V_ = V_.reshape(-1, 3) @ np.array(o.matrix_world)[:3, :3].T + np.array(o.matrix_world)[:3, 3]
            z_ = (V_ - np.array(co.location)) @ np.array(vr) - fd; e_ = V_[-1] if not o.name.startswith("Fuss") else V_[len(V_) - 5]; p_ = wc(sc, co, Vector(e_))
            print(o.name, "Tiefe %.3f..%.3f" % (z_.min(), z_.max()), "Ende", np.round(e_, 3), "Boden %.3f" % float(obenauf(e_[0], e_[1])), "Bild %.2f %.2f" % (p_[0], 1 - p_[1]))
    sys.exit()

sc.render.engine = "CYCLES"; c = sc.cycles
c.samples, c.use_denoising, c.max_bounces, c.transparent_max_bounces = PROBEN, not os.environ.get("AE_ROHBILD"), 7, 40
c.diffuse_bounces, c.glossy_bounces, c.transmission_bounces = 3, 3, 8
c.use_adaptive_sampling, c.adaptive_threshold, c.sample_clamp_indirect = True, .008, 6
c.caustics_reflective = c.caustics_refractive = False
sc.render.resolution_x, sc.render.resolution_y = BR, HO
if os.environ.get("AE_FENSTER"):                       # nur einen Ausschnitt rechnen (links, rechts, unten, oben von 0 bis 1), zum schnellen Ansehen
    sc.render.use_border = True; sc.render.border_min_x, sc.render.border_max_x, sc.render.border_min_y, sc.render.border_max_y = map(float, os.environ["AE_FENSTER"].split(","))
f = sc.render.image_settings; f.file_format, f.color_depth, f.color_mode, f.exr_codec = "OPEN_EXR", "16", "RGB", "DWAA"
sc.render.filepath = ZIEL
# Ameise und Erde mit derselben Blende in einem Bild: was gleich weit weg ist, ist gleich unscharf. Nur der ferne Wald wird mit größerer Blende dahinter gelegt.
import cv2
import OpenEXR

import entwickeln


def blende(b):
    cam.dof.aperture_fstop = (cam.lens / 1000) / b


def rgba(p):
    with OpenEXR.File(p) as d:
        k = d.channels(); return (k["RGBA"].pixels if "RGBA" in k else np.stack([k[x].pixels for x in "RGBA"], -1)).astype(np.float32)


T = ZIEL[:-4]; ALLE = [o for o in sc.collection.objects if o.type in ("MESH", "CURVES", "EMPTY")]; WOLKEN = [o for o in ALLE if o.name.split(".")[0] == "gruen"]; NAH = [o for o in ALLE if o not in WOLKEN]
GRENZE = 2.3          # ab hier (Abstand zur Kamera) die große Blende
cam.clip_end = GRENZE
for o in WOLKEN:
    o.visible_camera = False
sc.render.film_transparent = True; f.color_mode = "RGBA"; blende(oeff); sc.render.filepath = T + "_nah.exr"
bpy.ops.render.render(write_still=True)
cam.clip_start, cam.clip_end = GRENZE, 1000
for o in WOLKEN:
    o.visible_camera = True
sc.render.film_transparent = False; f.color_mode = "RGB"; blende(float(os.environ.get("AE_OEFFNUNG_HINTEN", ".030"))); sc.render.filepath = T + "_weit.exr"
c.samples, c.adaptive_threshold = max(24, PROBEN // 2), .02
if not SCHNELL:
    bpy.ops.render.render(write_still=True)
V = rgba(T + "_nah.exr"); al = np.clip(V[..., 3:], 0, 1)
L = np.maximum(V[..., :3] + (1 - al) * (.01 if SCHNELL else entwickeln.lesen(T + "_weit.exr")), 0)
cv2.imwrite(T + ".jpg", entwickeln.bild(L, 1, .90, .35, .5)[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 97])
if WAHL != "gesicht" and not os.environ.get("AE_PROBE"):          # Deckkraft der Ameise allein für den Schriftzug dahinter
    for o in NAH:
        o.visible_camera = True; o.is_holdout = o not in HELD
    cam.clip_start, cam.clip_end = .02, GRENZE
    for o in WOLKEN:
        o.visible_camera = False
    sc.render.film_transparent = True; f.color_mode = "RGBA"; blende(oeff); c.samples, c.use_denoising, c.max_bounces = 48, False, 0; sc.render.filepath = T + "_held.exr"
    bpy.ops.render.render(write_still=True); al = np.clip(rgba(T + "_held.exr")[..., 3:], 0, 1)
    cv2.imwrite(T + "_held.png", (np.concatenate([np.clip(L[..., ::-1], 0, 1), al], -1) * 255 + .5).astype(np.uint8))
