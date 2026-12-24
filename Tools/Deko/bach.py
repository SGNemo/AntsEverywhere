# -*- coding: utf-8 -*-
"""Entwurf: Bach mit kleinem Wasserfall im Terrarium, Vorschaubild ohne Unreal (Blender Cycles).
  python3 bach.py boden                 nur das Bett in out/bach schreiben (für bach_extra.py)
  python3 bach.py stufe                 nur Felsstufe und Wasserfilm nach out/bach/stufe.npz (für bach_backen.py)
  python3 bach.py AUSGABE [bach|fall|ufer|ganz ...] [--breite 1600] [--proben 64] [--ameisen 1]
Vorher wie bei bild.py: quellen_laden.py, backen.py, build/dekoszene out. Die Simulation bleibt unverändert: Bett und Felsstufe
werden nur in die fertige Sandoberfläche gedrückt. Achsen hier wie in Blender: x rechts, y nach hinten, z oben, cm von der Mitte."""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from scipy import ndimage as nd
from scipy.interpolate import splev, splprep
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
arg = sys.argv[1:]


def wahl(name, sonst):
    if name in arg:
        i = arg.index(name)
        v = arg[i + 1]
        del arg[i:i + 2]
        return type(sonst)(v)
    return sonst


MIT_GAST = "glob" in globals()           # läuft in der Szene von bild.py mit (bach_extra.py)
if MIT_GAST:
    arg = ["x"]
MIT_AMEISEN = int(os.environ.get("BACH_AMEISEN", 0)) if MIT_GAST else wahl("--ameisen", 1)
BR, PR = wahl("--breite", 1600), wahl("--proben", 64)
ZIEL, BILDER = os.path.abspath(arg[0]), arg[1:] or ["bach"]
AUS, NEU = os.path.join(HERE, "out"), os.path.join(HERE, "out", "bach")
os.makedirs(NEU, exist_ok=True)

# ---- Verlauf: Mitte (x, y), halbe Breite, Tiefe
WEG = np.array([(7.45, 3.30, .85, .36), (7.40, 2.70, 1.05, .42), (6.95, 1.85, .72, .30), (6.45, 1.0, .55, .24), (6.30, .05, .58, .25), (6.75, -.95, .52, .24),
                (7.30, -1.9, .60, .26), (7.60, -2.9, .92, .34), (7.60, -4.0, 1.20, .42), (7.45, -4.5, 1.0, .36)])
tck, _ = splprep(WEG.T, s=0, k=3)
LAUF = np.array(splev(np.linspace(0, 1, 900), tck)).T
LAENGE = np.r_[0, np.cumsum(np.linalg.norm(np.diff(LAUF[:, :2], axis=0), axis=1))]
BAUM = cKDTree(LAUF[:, :2])
rng = np.random.default_rng(11)


def rauschen(p, f, saat, okt=4):
    """glattes Rauschen aus Wellen, ungefähr -1..1"""
    r = np.random.default_rng(saat)
    h = 0
    for k in range(okt * 6):
        a, ph, ff = r.uniform(0, 2 * math.pi), r.uniform(0, 6.28), f * 1.35 ** (k / 3)
        h = h + np.sin(p[..., 0] * ff * math.cos(a) + p[..., 1] * ff * math.sin(a) + ph) / 1.35 ** (k / 3 * .8)
    return h / 3.2


def fluss(p):
    """Abstand zur Ufer-Linie (negativ = Wasser, in halben Breiten gemessen und als cm), Weg entlang, halbe Breite, Tiefe, Abstand zur Mitte"""
    d, i = BAUM.query(p)
    q = LAUF[i]
    w = q[:, 2] * (1 + .13 * rauschen(p, 2.2, 3) + .05 * rauschen(p, 7, 4))
    return d - w, LAENGE[i], w, q[:, 3], d


# ---- Boden: Höhenkarte der jetzigen Oberfläche, Bett eindrücken, hinten rechts eine Kuppe für die Felsen
P = np.fromfile(os.path.join(AUS, "sand_p.bin"), np.float32).reshape(-1, 3).astype(float)
I = np.fromfile(os.path.join(AUS, "sand_i.bin"), np.int32).reshape(-1, 3)
W = np.fromfile(os.path.join(AUS, "sand_w.bin"), np.float32).reshape(-1, 2)
gx = np.clip(((P[:, 0] + 10) * 10).astype(int), 0, 199)
gy = np.clip(((P[:, 2] + 6) * 10).astype(int), 0, 119)
S0 = json.load(open(os.path.join(AUS, "szene.json")))["erde"]
H0 = np.full((200, 120), -1e9)
np.maximum.at(H0, (gx, gy), P[:, 1])
leer = H0 < S0 - 1.5                                                            # Säulen ohne eigenen Punkt: Nachbar nehmen
H0 = H0[tuple(nd.distance_transform_edt(leer, return_distances=False, return_indices=True))]
H0 = nd.gaussian_filter(H0, .7)
RUHIG = nd.gaussian_filter(H0, 6)


def karte(K, p):
    return nd.map_coordinates(K, [(p[:, 0] + 10) * 10 - .5, (p[:, 1] + 6) * 10 - .5], order=1, mode="nearest")


_l = karte(RUHIG, LAUF[:, :2])
SPIEGEL = np.minimum.accumulate(_l - .13)                                     # Wasser läuft nur bergab
SPIEGEL = np.minimum(SPIEGEL, SPIEGEL[0] - .025 * LAENGE)                     # 2 bis 3 % Gefälle
for ort, stufe in ((2.6, .05), (5.0, .05)):                                    # zwei kleine Schwellen
    SPIEGEL = SPIEGEL - stufe / (1 + np.exp(-(LAENGE - ort) / .10))


def pegel(p):
    _, i = BAUM.query(p)
    return SPIEGEL[i]


PEGEL = nd.gaussian_filter(pegel(np.stack(np.meshgrid((np.arange(200) + .5) / 10 - 10, (np.arange(120) + .5) / 10 - 6, indexing="ij"), -1).reshape(-1, 2)).reshape(200, 120), .6)


def boden(p, alt):
    d, s, w, t, m = fluss(p)
    pg = karte(PEGEL, p)
    bett = pg - t * np.clip(1 - (m / w) ** 2, 0, 1) ** .7 + .035 * rauschen(p, 9, 5)
    kuppe = 1.75 * np.exp(-(((p[:, 0] - 7.7) / 1.9) ** 2 + ((p[:, 1] - 5.1) / 1.15) ** 2) ** 1.4)
    land = np.maximum(alt + kuppe, pg + .05)
    k = np.clip(d / 1.15, 0, 1)
    ufer = pg + .03 + (land - pg - .03) * (k * k * (3 - 2 * k))
    return np.where(d < 0, np.minimum(bett, pg - .0 + .03 * np.clip(1 + d / .08, 0, 1)), ufer)


XY = P[:, [0, 2]]
alt = karte(H0, XY)
dz = boden(XY, alt) - alt
tief = np.clip((alt - P[:, 1]) / 3.0, 0, 1)
P[:, 1] += dz * (1 - tief) ** 1.5
d_ = fluss(XY)[0]
nass = np.clip(1 - (d_ - .1) / (.55 + .2 * rauschen(XY, 3, 8)), 0, 1) * (tief < .4)
W[:, 0] = np.maximum(W[:, 0], nass * 1.25)
n_ = np.zeros_like(P)
fn = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]])
for k in range(3):
    np.add.at(n_, I[:, k], fn)
alt_n = np.fromfile(os.path.join(AUS, "sand_n.bin"), np.float32).reshape(-1, 3)
if (n_ * alt_n).sum() < 0:
    n_ = -n_
n_ /= np.linalg.norm(n_, axis=1, keepdims=True) + 1e-12
if not MIT_GAST:
    for name, a in (("p", P), ("n", n_), ("w", W)):
        a.astype(np.float32).tofile(os.path.join(NEU, "sand_%s.bin" % name))
    I.tofile(os.path.join(NEU, "sand_i.bin"))

S = json.load(open(os.path.join(AUS, "szene.json")))
q = np.array([i[1:4] for i in S["inst"]])
pq = q[:, [0, 2]]
dq = fluss(pq)[0]
hub = boden(pq, karte(H0, pq)) - karte(H0, pq)
bleibt = []
for k, i in enumerate(S["inst"]):
    name = S["meshes"][i[0]][0]
    x, y = pq[k]
    rand = {"SM_Rinde_A": 9, "SM_Stein_Braun": 9, "SM_Calathea_A": 9, "SM_Blattpflanze": -9}.get(name, .75 if "Kiesel" in name or "Zweig" in name else .28 if "Polster" in name else .12)
    if name.startswith("SM_Kies_") and x > 2.4 or dq[k] < rand and x > 3 or math.hypot((x - 7.6) / 1.9, (y - 4.6) / 1.4) < 1:
        continue
    i[2] += hub[k]
    if name == "SM_Blattpflanze":                                             # Blätter gäben den Blick auf den Lauf nicht frei
        i[1], i[3] = i[1] + .6, i[3] - .9
    bleibt.append(i)
S["inst"], S["ants"] = bleibt, []
if not MIT_GAST:
    json.dump(S, open(os.path.join(NEU, "szene.json"), "w"))

print("Boden", H0.min().round(2), H0.max().round(2), "Spiegel", SPIEGEL[0].round(2), SPIEGEL[-1].round(2))

# ---- Szene von bild.py ohne deren Kamera
if BILDER == ["bach"] and ZIEL.endswith("boden"):
    sys.exit()
if MIT_GAST:
    for o in [o for o in bpy.data.objects if o.name.startswith(("V_SM_Schale_Wasser", "V_SM_Spiegel_Wasser"))]:
        bpy.data.objects.remove(o)                                             # der Bach ersetzt die Wasserschale
else:
    quell = open(os.path.join(HERE, "bild.py"), encoding="utf-8").read().split('cam = bpy.data.cameras.new("c")')[0]
    quell = quell.replace(', ("3", "Wasser", "felsen")', ",")                      # der Bach ersetzt die Wasserschale
    sys.argv = ["bild.py", ZIEL, "x", "--szene", NEU]
    glob = {"__name__": "bild", "__file__": os.path.join(HERE, "bild.py")}
    exec(compile(quell, "bild.py", "exec"), glob)
sc, Mat, stein_mat = glob["sc"], glob["Mat"], glob["stein_mat"]


def neu(name, v, f, mat, glatt=True):
    me = bpy.data.meshes.new(name)
    me.from_pydata(np.asarray(v, float).tolist(), [], np.asarray(f, int).tolist())
    if glatt:
        me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    if mat:
        me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    return o


# nasse Erde glänzt
bm = bpy.data.materials["boden"]
nt = bm.node_tree
at = next(n for n in nt.nodes if n.type == "ATTRIBUTE")
se = nt.nodes.new("ShaderNodeSeparateXYZ")
mr = nt.nodes.new("ShaderNodeMapRange")
nt.links.new(at.outputs[1], se.inputs[0])
nt.links.new(se.outputs[0], mr.inputs[0])
for i, v in ((1, .7), (2, 1.2), (3, .92), (4, .30)):
    mr.inputs[i].default_value = v
nt.links.new(mr.outputs[0], next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED").inputs["Roughness"])


# ---- Felsen aus Scans (rock_moss_set, Poly Haven, CC0)
def nass_machen(mat, von, bis):
    """dunkler und glänzend, wo es nah am Wasser liegt: Attribut 'Nass' 0..1"""
    t = mat.node_tree
    b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    a = t.nodes.new("ShaderNodeAttribute")
    a.attribute_name = "Nass"
    for eing, blend, ziel in (("Base Color", "MULTIPLY", von), ("Roughness", "MIX", bis)):
        alt_ = b.inputs[eing].links[0].from_socket if b.inputs[eing].links else None
        x = t.nodes.new("ShaderNodeMix")
        x.data_type, x.blend_type = "RGBA", blend
        t.links.new(a.outputs[2], x.inputs[0])
        if alt_:
            t.links.new(alt_, x.inputs[6])
        else:
            w_ = b.inputs[eing].default_value
            x.inputs[6].default_value = (w_,) * 3 + (1,) if isinstance(w_, float) else w_
        x.inputs[7].default_value = (ziel,) * 3 + (1,)
        t.links.new(x.outputs[2], b.inputs[eing])


FELS = {}
for a in ("rock_moss_set_01", "rock_moss_set_02"):               # laden: quellen_laden.asset(NAME)
    da = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(HERE, "quellen", a, a + ".gltf"))
    for o in set(bpy.data.objects) - da:
        if o.type == "MESH":
            me = o.data
            c = np.empty(len(me.vertices) * 3, np.float32)
            me.vertices.foreach_get("co", c)
            c = c.reshape(-1, 3)
            c = (c - (c.max(0) + c.min(0)) / 2) / np.ptp(c, axis=0).max()
            me.vertices.foreach_set("co", c.ravel())
            FELS[o.name[-6:]] = me
        bpy.data.objects.remove(o)
for m in {m for me in FELS.values() for m in me.materials}:
    nass_machen(m, .42, .16)
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")      # gelblichen Fels etwas grauer, passend zum Kies
    hs = m.node_tree.nodes.new("ShaderNodeHueSaturation")
    l_ = b.inputs["Base Color"].links[0].from_socket
    hs.inputs["Saturation"].default_value, hs.inputs["Value"].default_value = .72, 1.25
    m.node_tree.links.new(l_, hs.inputs["Color"])
    m.node_tree.links.new(hs.outputs[0], b.inputs["Base Color"])

STUFE = [   # Fels, Ort, Größe, Drehung (Grad)
    ("rock10", (7.55, 4.55, 21.05), 3.3, (8, 0, 4)), ("rock11", (5.75, 4.55, 20.85), 2.5, (0, 6, 28)), ("rock08", (8.8, 4.3, 20.95), 2.1, (4, 0, -30)),
    ("rock13", (6.75, 5.25, 21.35), 2.0, (0, 10, 15)), ("rock09", (8.6, 5.25, 21.45), 2.0, (0, -8, 160)), ("rock07", (6.15, 3.45, 20.15), 1.35, (0, 0, 50)),
    ("rock12", (8.85, 3.0, 20.05), 1.3, (0, 0, -70)), ("rock11", (7.7, 4.15, 19.9), 2.3, (0, 0, 185)), ("rock12", (5.6, 1.55, 19.95), .8, (0, 0, 80)),
    ("rock08", (7.75, .75, 19.95), 1.0, (0, 0, 20)), ("rock07", (5.45, -.75, 19.95), .75, (0, 0, 120)), ("rock11", (8.55, -1.75, 19.95), .95, (0, 0, 200)),
    ("rock13", (6.15, -2.75, 19.9), .9, (0, 0, 100))]
fv, ff, basis = [], [], 0
for name, ort, gr, dr in STUFE:
    me = FELS[name].copy()
    M = Matrix.Translation(ort) @ Matrix.Rotation(math.radians(dr[2]), 4, "Z") @ Matrix.Rotation(math.radians(dr[1]), 4, "Y") @ Matrix.Rotation(math.radians(dr[0]), 4, "X") @ Matrix.Scale(gr, 4)
    if gr < 1.2:       # Ufersteine auf den Boden setzen, ein Drittel steckt drin
        p_ = np.array([ort[:2]])
        M.translation.z = float(boden(p_, karte(H0, p_))[0]) + .10 * gr
    c = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", c)
    c = c.reshape(-1, 3) @ np.array(M.to_3x3()).T + np.array(M.translation)
    me.vertices.foreach_set("co", c.astype(np.float32).ravel())
    me.update()
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    t = [tuple(p.vertices) for p in me.polygons]
    fv.append(c)
    ff += [tuple(basis + i for i in p) for p in t]
    basis += len(c)
    o["von"] = basis - len(c)
    if len([1 for x in sc.objects if "von" in x.keys()]) == 8:
        STUFE_ENDE = (basis, len(ff))                                          # bis hier die Felsstufe, danach einzelne Ufersteine
fv = np.concatenate(fv)
FB = BVHTree.FromPolygons(fv.tolist(), ff)

# ---- Wasserfall: im Bild von schräg vorn oben (45°) liegt der Film auf dem Fels und fällt frei, wo er zurückspringt
RI, AB = Vector((0, -math.sin(math.radians(45)), math.cos(math.radians(45)))), Vector((0, -math.cos(math.radians(45)), -math.sin(math.radians(45))))
U0 = np.array([7.5, 4.85, 22.2])
nu, na, st = 230, 400, .013
u = (np.arange(nu) - nu / 2) * st
a_ = np.arange(na) * st
N = np.full((nu, na), np.nan)
for i in range(nu):
    for j in range(na):
        o = Vector(U0) + Vector((u[i], 0, 0)) + AB * float(a_[j]) + RI * 6
        h = FB.ray_cast(o, -RI, 12)
        if h[0] is not None:
            N[i, j] = 6 - h[3]
bodenlinie = float(karte(PEGEL, np.array([[7.45, 3.1]]))[0])
N = np.where(np.isnan(N), -9, N)
roh = N.copy()
huelle = nd.grey_closing(N, size=(9, 71))          # springt der Fels zurück, fällt das Wasser frei von der Kante
huelle = nd.gaussian_filter(huelle, (2.2, 5))
aa, uu = np.meshgrid(a_, u)
s_ = aa
mitte = .10 * np.sin(s_ * 1.7 + .6) + .04 * np.sin(s_ * 5.1)
dicke = np.zeros_like(uu)
for v0, br, st_, ph in ((-.56, .20, .060, 0), (-.20, .27, .085, 1.3), (.22, .28, .080, 2.4), (.60, .19, .060, 4.0), (.92, .07, .036, 5.1)):       # Strähnen: Oberflächenspannung zieht das Wasser zusammen
    m_ = mitte + v0 * (1 - .20 * np.clip(s_ - .8, 0, 2)) + .035 * np.sin(s_ * 3.3 + ph * 2)
    b_ = br * (1 + .18 * np.sin(s_ * 4.2 + ph))
    dicke = np.maximum(dicke, st_ * np.clip(1 - ((uu - m_) / b_) ** 2, -1, 1))
dicke = nd.gaussian_filter(np.maximum(dicke, -.02), (1.6, 1.5))
dicke = dicke + np.where(dicke > .004, .009 * np.sin(s_ * 30 + 3 * np.sin(uu * 9) + 2 * np.sin(s_ * 7)) * np.clip(s_ - .5, 0, 1), 0)
anfang = np.argmax(roh > -8, axis=1).min() * st
dicke = np.where(dicke > 0, dicke * np.clip((aa - anfang - .15) / .7, 0, 1), dicke)            # oben sickert es aus der Spalte, statt als Kante zu beginnen
da = dicke > .004
wn = huelle + dicke
ort = U0[None, None] + uu[..., None] * np.array([1, 0, 0]) + aa[..., None] * np.array(AB)
vorn, hint = ort + wn[..., None] * np.array(RI), ort + (huelle - .012 - .25 * dicke)[..., None] * np.array(RI)
da &= (vorn[..., 2] > bodenlinie - .06) & (roh > -8) | (vorn[..., 2] > bodenlinie - .06) & (aa > 1)
lab, n_l = nd.label(da)
if n_l:
    da = lab == 1 + np.argmax([(lab == k + 1).sum() for k in range(n_l)])


def matte(vorn, hint, da):
    """geschlossener Körper aus Vorder- und Rückseite eines Rasters"""
    zelle = da[:-1, :-1] & da[1:, :-1] & da[1:, 1:] & da[:-1, 1:]
    nn = vorn.shape[0] * vorn.shape[1]
    ix = np.arange(nn).reshape(vorn.shape[:2])
    i, j = np.nonzero(zelle)
    A, B_, C, D = ix[i, j], ix[i + 1, j], ix[i + 1, j + 1], ix[i, j + 1]
    f = [np.stack([A, D, C, B_], 1)]
    if hint is not None:
        f.append(np.stack([A, B_, C, D], 1) + nn)
        kant = np.concatenate([np.stack([A, D], 1), np.stack([D, C], 1), np.stack([C, B_], 1), np.stack([B_, A], 1)])
        voll = set(map(tuple, kant.tolist()))
        r = np.array([k for k in voll if (k[1], k[0]) not in voll])
        f.append(np.stack([r[:, 1], r[:, 0], r[:, 0] + nn, r[:, 1] + nn], 1))
    v = vorn.reshape(-1, 3) if hint is None else np.concatenate([vorn.reshape(-1, 3), hint.reshape(-1, 3)])
    f = np.concatenate(f)
    b, inv = np.unique(f, return_inverse=True)
    return v[b], inv.reshape(f.shape)


def wasser_mat(name, unruhe):
    m = Mat(name)
    m.b.inputs["Base Color"].default_value = (.955, .985, .965, 1)
    m.b.inputs["Roughness"].default_value = .015
    m.b.inputs["IOR"].default_value = 1.333
    m.b.inputs["Transmission Weight"].default_value = 1.0
    nz = m.n("ShaderNodeTexNoise")
    m.link(m.n("ShaderNodeNewGeometry").outputs["Position"], nz.inputs[0])
    nz.inputs[2].default_value, nz.inputs[3].default_value = 5.0, 3
    bu = m.n("ShaderNodeBump")
    bu.inputs[0].default_value, bu.inputs[1].default_value = unruhe, .02
    m.link(nz.outputs[0], bu.inputs["Height"])
    m.link(bu.outputs[0], m.b.inputs["Normal"])
    # Schattenstrahlen gehen durch: sonst liegt das Bett ohne Kaustik im Dunkeln
    lp, tr, mx = m.n("ShaderNodeLightPath"), m.n("ShaderNodeBsdfTransparent"), m.n("ShaderNodeMixShader")
    tr.inputs[0].default_value = (.90, .95, .92, 1)
    m.link(lp.outputs["Is Shadow Ray"], mx.inputs[0])
    m.link(m.b.outputs[0], mx.inputs[1])
    m.link(tr.outputs[0], mx.inputs[2])
    m.link(mx.outputs[0], next(n for n in m.t.nodes if n.type == "OUTPUT_MATERIAL").inputs[0])
    return m.m


wmat = wasser_mat("wasser", .25)
v, f = matte(vorn, hint, da)
# Felsstufe und Wasserfilm fürs Spiel (bach_backen.py), Nullpunkt = Spalte (175, 104) auf dem Wasserspiegel des Beckens
_n0 = np.array([7.55, 4.45, bodenlinie])
np.savez(os.path.join(NEU, "stufe.npz"), fv=fv[:STUFE_ENDE[0]] - _n0, ff=np.array(sum(([(p[0], p[k], p[k + 1]) for k in range(1, len(p) - 1)] for p in ff[:STUFE_ENDE[1]]), [])),
         wv=v - _n0, wf=f, lauf=LAUF)
neu("wasserfall", v, f, wmat)
unten = vorn[da & (vorn[..., 2] < bodenlinie + .05)]
EIN = unten.mean(0) if len(unten) else np.array([7.5, 3.1, bodenlinie])
print("Wasserfall trifft bei", EIN.round(2), "Fallhöhe", round(vorn[da][:, 2].max() - bodenlinie, 2))

if ZIEL.endswith("stufe"):
    sys.exit()

# ---- Bach: Höhenfeld mit Kringeln unter dem Fall und Strömungswellen
st = .02
xs, ys = np.arange(4.6, 9.6, st), np.arange(-5.8, 4.6, st)
G = np.stack(np.meshgrid(xs, ys, indexing="ij"), -1)
g2 = G.reshape(-1, 2)
d, s, w_, t_, m_ = fluss(g2)
_, i_ = BAUM.query(g2)
ri = np.gradient(LAUF[:, :2], axis=0)
ri /= np.linalg.norm(ri, axis=1, keepdims=True)
quer = ((g2 - LAUF[i_, :2]) * np.stack([-ri[i_, 1], ri[i_, 0]], 1)).sum(1)
fern = np.hypot(g2[:, 0] - EIN[0], g2[:, 1] - EIN[1])
z = karte(PEGEL, g2)
z += .007 * np.sin(fern * 26 + .5 * rauschen(g2, 4, 9)) * np.exp(-fern / .55) + .02 * np.exp(-(fern / .22) ** 2) * rauschen(g2, 22, 12)
strom = np.clip(.62 / np.maximum(w_, .3), .3, 1.2) ** 2
z += .012 * strom * rauschen(np.stack([s * 3.2, quer * 8], 1), 1.0, 13)
for ort_, _s in ((2.6, .07), (5.0, .08)):                                       # hinter den Schwellen stehen kleine Wellen
    q_ = s - ort_
    z += .009 * (.6 + .7 * rauschen(g2, 5, 15)) * np.sin(q_ * 21 + 2.6 * np.cos(quer * 4) + 1.5 * rauschen(g2, 3, 16)) * np.exp(-np.clip(q_, 0, 9) / .38) * (q_ > -.05) * np.clip(1 - np.abs(quer) / w_, 0, 1)
Z = z.reshape(G.shape[:2])
grund = boden(g2, karte(H0, g2)).reshape(Z.shape)
da = (d.reshape(Z.shape) < .10) & (Z > grund - .05)
Z = nd.gaussian_filter(Z, .8)
rand_ = nd.distance_transform_edt(Z > grund) * st
Z = Z + .028 * np.exp(-rand_ / .07)                                             # Wasser zieht sich am Ufer hoch
v, f = matte(np.concatenate([G, Z[..., None]], -1), None, da)
neu("bach", v, f, wmat)
WB = BVHTree.FromPolygons(v.tolist(), f.tolist())

# Nässe der Felsen: am Wasserfilm und dicht über dem Bach
kd = cKDTree(np.concatenate([vorn[(dicke > .004)].reshape(-1, 3)[::7]]))
kb = cKDTree(v[::9])
for o in [o for o in sc.objects if "von" in o.keys()]:
    c = fv[o["von"]:o["von"] + len(o.data.vertices)]
    k1, _ = kd.query(c)
    k2, _ = kb.query(c)
    wert = np.clip(np.maximum(1.25 - k1 / .28, 1.3 - k2 / .16) + .25 * rauschen(c[:, :2] * 3 + c[:, 2:3], 2, 21), 0, 1)
    aN = o.data.attributes.new("Nass", "FLOAT", "POINT")
    aN.data.foreach_set("value", wert.astype(np.float32))

# ---- Kies im Bett und am Ufer: viele kleine, wenige große; trocken hell, nass dunkel
kies = [n for n in ("Kies_A", "Kies_B", "Kies_C", "Kiesel_A", "Kiesel_B", "Kiesel_C", "Kiesel_D")]
farben = [(.30, .24, .175), (.17, .145, .12), (.36, .33, .28), (.115, .095, .08), (.22, .15, .095), (.46, .43, .37), (.14, .13, .125)]


def kies_mat(k, feucht):
    m = Mat("kies%d%d" % (k, feucht))
    tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    nz = m.n("ShaderNodeTexNoise")
    m.link(tc, nz.inputs[0])
    nz.inputs[2].default_value, nz.inputs[3].default_value = 7.0, 6
    ra = m.n("ShaderNodeValToRGB")
    c = np.array(farben[k]) * (.50 if feucht else 1)
    ra.color_ramp.elements[0].position, ra.color_ramp.elements[1].position = .33, .68
    ra.color_ramp.elements[0].color, ra.color_ramp.elements[1].color = (*(c * .55), 1), (*(c * 1.35), 1)
    m.link(nz.outputs[0], ra.inputs[0])
    m.link(ra.outputs[0], m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = .22 if feucht else .72
    bu = m.n("ShaderNodeBump")
    bu.inputs[0].default_value, bu.inputs[1].default_value = .35, .03
    m.link(nz.outputs[0], bu.inputs["Height"])
    m.link(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


KM = [[kies_mat(k, n) for n in (0, 1)] for k in range(len(farben))]
KN = {}
zahl = 0
for lage, menge in (("bett", 5200), ("ufer", 3600)):
    p = np.stack([rng.uniform(4.6, 9.6, menge * 5), rng.uniform(-5.7, 4.2, menge * 5)], 1)
    d, s, w_, t_, m_ = fluss(p)
    fleck = rauschen(p, 1.6, 31)
    ok = d < -.02 if lage == "bett" else (d >= -.05) & (rng.random(len(p)) < np.exp(-np.maximum(d, 0) / (.22 + .22 * np.clip(fleck, 0, 1.5))))
    p, d = p[ok][:menge], d[ok][:menge]
    hoehe = boden(p, karte(H0, p))
    pg = karte(PEGEL, p)
    for (x, y), h, dd, wl in zip(p, hoehe, d, pg):
        gr = .045 + .05 * rng.random() + .24 * rng.random() ** 9 * (1.3 if lage == "ufer" else 1)
        n = kies[rng.integers(3)] if gr < .13 else kies[rng.integers(3, 7)]
        feucht = int(h < wl + .05 + .03 * rng.random())
        k = int(rng.choice(len(farben), p=[.24, .2, .12, .16, .14, .05, .09]))
        if (n, k, feucht) not in KN:
            me = bpy.data.meshes["V_SM_" + n].copy()
            me.name = "Bachkies"
            me.materials.clear()
            me.materials.append(KM[k][feucht])
            KN[n, k, feucht] = me
        o = bpy.data.objects.new("kies", KN[n, k, feucht])
        sk = gr if n.startswith("Kies_") else gr / .85
        o.matrix_world = Matrix.Translation((x, y, h + .10 * gr)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(rng.normal(0, .3), 4, "X") @ Matrix.Diagonal((sk, sk * rng.uniform(.75, 1.1), sk * rng.uniform(.6, .9), 1))
        sc.collection.objects.link(o)
        zahl += 1
print("Kies", zahl)

# ---- Blasen und Tropfen am Fuß des Falls
blase = Mat("blase")
blase.b.inputs["Transmission Weight"].default_value, blase.b.inputs["Roughness"].default_value, blase.b.inputs["IOR"].default_value = 1, .02, 1.25
bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, radius=1)
ku = bpy.context.object
ku.data.materials.append(blase.m)
ku.data.polygons.foreach_set("use_smooth", np.ones(len(ku.data.polygons), bool))
for _ in range(170):
    a, r = rng.uniform(0, 6.28), abs(rng.normal(0, .24))
    x, y, gr = EIN[0] + 1.3 * r * math.cos(a), EIN[1] - .05 + r * math.sin(a) * .8 - .12 * r, .010 + .026 * rng.random() ** 3
    if fluss(np.array([[x, y]]))[0][0] > -.05:
        continue
    o = bpy.data.objects.new("blase", ku.data)
    o.matrix_world = Matrix.Translation((x, y, float(karte(PEGEL, np.array([[x, y]]))[0]) + gr * .35)) @ Matrix.Scale(gr, 4)
    sc.collection.objects.link(o)
bpy.data.objects.remove(ku)

# ---- Moos auf den Felsen (oben, abseits vom Strahl), Farne und Gras daneben
pm = bpy.data.materials.get("polster") or glob["polster_mat"]()
gesetzt = 0
for _ in range(6000):
    x, y = rng.uniform(4.9, 9.7), rng.uniform(2.6, 5.8)
    h = FB.ray_cast(Vector((x, y, 26)), Vector((0, 0, -1)), 12)
    if h[0] is None or h[1].z < .55 or h[0].z < 20.4:
        continue
    k, _i = kd.query(np.array(h[0]))
    f_ = rauschen(np.array([[x, y]]), 1.5, 41)[0] + .5 * (h[1].z - .8)
    if k < .26 or f_ < .10 + .45 * rng.random():
        continue
    me = bpy.data.meshes["V_SM_Polster_" + "ABCD"[rng.integers(4)]]
    if not me.materials:
        me.materials.append(pm)
    o = bpy.data.objects.new("moos", me)
    r_ = Vector((0, 0, 1)).rotation_difference((h[1] + Vector((0, 0, .6))).normalized()).to_matrix().to_4x4()
    o.matrix_world = Matrix.Translation(h[0] - h[1] * .02) @ r_ @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Scale(.16 + .30 * min(1, max(0, f_)) * rng.uniform(.6, 1), 4)
    sc.collection.objects.link(o)
    gesetzt += 1
print("Moos auf Fels", gesetzt)
for x, y, dr, gr in ((5.0, 3.6, .3, .75), (9.0, 2.35, 2.2, .55), (4.9, 1.9, 4.0, .45)):
    me = bpy.data.meshes["V_SM_Farn"]
    p_ = np.array([[x, y]])
    o = bpy.data.objects.new("farn", me)
    if not me.materials:
        me.materials.append(glob["deko_mat"]("farn"))
    o.matrix_world = Matrix.Translation((x, y, float(boden(p_, karte(H0, p_))[0]) - .05)) @ Matrix.Rotation(dr, 4, "Z") @ Matrix.Scale(gr, 4)
    sc.collection.objects.link(o)

# ---- Ameisen beim Trinken: Modell der Steam-Bilder
if MIT_AMEISEN:
    KINO = os.path.join(HERE, "..", "IntroLab", "kino")
    sys.path.insert(0, KINO)
    import nah  # noqa: F401  (tauscht die Körperteile gegen die feinen aus)
    import tier
    sc.view_layers[0].update()
    dg = bpy.context.evaluated_depsgraph_get()
    zoo = tier.Zoo(sc.collection)
    nrm = tier.nrm

    def fest(x, y):
        """oberste feste Stelle (kein Wasser, kein Moos)"""
        z0 = 27.0
        for _ in range(8):
            ok_, p, _n, _i, o, _m = sc.ray_cast(dg, Vector((x, y, z0)), Vector((0, 0, -1)))
            if not ok_:
                return float(boden(np.array([[x, y]]), karte(H0, np.array([[x, y]])))[0])
            if o.name.split(".")[0] in ("sand", "kies") or "von" in o.keys():
                return p.z
            z0 = p.z - 1e-3
        return p.z

    def ameise(x, y, kurs, trinkt, saat):
        r = np.random.default_rng(saat)
        a = math.radians(kurs)
        f0, s0 = np.array([math.cos(a), math.sin(a), 0.]), np.array([math.sin(a), -math.cos(a), 0.])
        o = np.array([x, y, 0.])
        fu = []
        for k in range(6):
            sd, p = (-1 if k < 3 else 1), k % 3
            q_ = o + s0 * sd * ((.108, .150, .115)[p] + r.normal(0, .012)) + f0 * ((.105, 0, -.205)[p] + (.03 if (k % 2) else -.03) * (not trinkt) + r.normal(0, .01))
            q_[2] = fest(q_[0], q_[1]) + .003
            fu.append(q_)
        fu = np.array(fu)
        f = nrm(nrm(fu[[0, 3]].mean(0) - fu[[2, 5]].mean(0)) * .7 + f0 * .3 - np.array([0, 0, .34 if trinkt else 0]))
        u_ = nrm(np.array([0, 0, 1.]) - f * f[2])
        s1 = np.cross(f, u_)
        b = o.copy()
        b[2] = np.sort(fu[:, 2])[2:].mean() + .076
        ng = math.radians(46 if trinkt else 6)
        kf, ka = nrm(f * math.cos(ng) - u_ * math.sin(ng)), nrm(f * math.sin(ng) + u_ * math.cos(ng))
        Hk = b + f * .068 + u_ * .004 + kf * .047
        Lb = b - f0 * .168
        Lb[2] = b[2] + (.022 if trinkt else -.012)
        gel = []
        for k in range(6):
            sd, p = (-1 if k < 3 else 1), k % 3
            hi = [(.0165, -.020, .040), (.020, -.019, .005), (.019, -.018, -.024)][p]
            h_ = b + s1 * sd * hi[0] + u_ * hi[1] + f * hi[2]
            m1 = (h_ + fu[k]) * .5
            m1[2] = b[2] + .055
            gel += [h_, m1, fu[k]]
        ks = np.cross(kf, ka)
        for sd in (-1, 1):
            an = Hk + ks * sd * .0165 + ka * .0245 + kf * .0165
            kn = an + nrm(ks * sd * .75 + ka * .8 + f * .4) * .10
            gel += [an, kn, kn + nrm(ks * sd * (.25 + .2 * r.random()) - ka * (.1 + .3 * r.random()) + f * .9) * .125]
        e = lambda q_: np.array([q_], float)  # noqa: E731
        t = dict(art="A", g=1.0, kopf=e(Hk), brust=e(b), leib=e(Lb), auf=e(u_), vor=e(f), kopfvor=e(kf), kopfauf=e(ka), gelenke=np.array(gel)[None], luft=np.zeros((1, 1)), spalt=.12 if trinkt else .05)
        for n, l in tier.ameise_teile(t):
            zoo.setze(n, l)
        return Hk

    def ans_ufer(s0, seite, versatz, saat):
        """trinkt an der Uferlinie beim Weg s0; seite -1 links, 1 rechts vom Lauf"""
        i = int(np.searchsorted(LAENGE, s0))
        nq = np.array([-ri[i, 1], ri[i, 0]]) * seite
        for l in np.arange(1.6, .05, -.02):                         # von außen kommend: erste Stelle, an der oben Wasser liegt
            q_ = LAUF[i, :2] + nq * l
            ok_, _p, _n, _i, o, _m = sc.ray_cast(dg, Vector((*q_, 27)), Vector((0, 0, -1)))
            if ok_ and o.name.startswith("bach"):
                break
        q_ = q_ + nq * (.075 + versatz)
        kurs = math.degrees(math.atan2(-nq[1], -nq[0])) + np.random.default_rng(saat).normal(0, 14)
        TRINKT.append(np.array([-nq[0], -nq[1], 0]))
        return ameise(q_[0], q_[1], kurs, True, saat)

    TRINKT = []
    KOPF = [ans_ufer(3.05, -1, 0, 1), ans_ufer(3.62, -1, .02, 2), ans_ufer(1.95, -1, 0, 3), ans_ufer(4.4, -1, .01, 4), ans_ufer(3.3, 1, 0, 5), ans_ufer(6.9, -1, 0, 6), ans_ufer(6.3, -1, 0, 7)]
    ameise(5.05, .55, 200, False, 8)
    ameise(4.75, -.35, 15, False, 9)
    ameise(4.35, 1.1, 340, False, 10)
    ameise(5.35, -1.95, 160, False, 11)
else:
    KOPF = [np.array([5.9, .3, 20.0])]

if not MIT_GAST:
    # ---- Kamera (Licht wie im Spiel aus bild.py)
    cam = bpy.data.cameras.new("c")
    co = bpy.data.objects.new("c", cam)
    sc.collection.objects.link(co)
    sc.camera = co
    cam.clip_start = .05
    K0, KV = Vector(KOPF[0]), Vector((1.0, -1.35, .85))
    if MIT_AMEISEN:           # freie Sicht auf eine trinkende Ameise von der Seite suchen
        sc.view_layers[0].update()
        dg = bpy.context.evaluated_depsgraph_get()
        beste = -1
        for h_, v_ in zip(KOPF, TRINKT):
            for sd in (-1, 1):
                t_ = np.array([-v_[1], v_[0], 0]) * sd
                for vor in (.2, .55, .9):
                    ko_ = Vector(h_ + t_ * 1.35 + v_ * vor + np.array([0, 0, .62]))
                    frei = 0
                    for w_ in np.linspace(-.30, .25, 12):
                        zi = Vector(h_ + v_ * w_ + np.array([0, 0, .0]))
                        ri_ = zi - ko_
                        ok_, p_, _n, _i, o_, _m = sc.ray_cast(dg, ko_, ri_.normalized())
                        frei += ok_ and (p_ - ko_).length > ri_.length - .12
                    hell = (t_ * 1.35 + v_ * vor)[1] < 0                             # Zimmer im Rücken, Sonne von hinten
                    if frei + 1.5 * hell > beste:
                        beste, K0, KV = frei + 1.5 * hell, Vector(h_), ko_ - Vector(h_)
        print("Nahbild", beste, [round(x, 2) for x in K0], [round(x, 2) for x in KV])
    SICHT = {   # Ort, Ziel, Brennweite, Seitenverhältnis, Schärfe auf, Blende
        "bach": ((9.3, -7.2, 24.6), (6.55, 1.2, 20.25), 38, .66, (6.7, .6, 19.8), 9.0),
        "fall": ((5.7, -.9, 21.9), (7.5, 3.6, 20.95), 40, .72, (7.45, 3.4, 20.7), 7.0),
        "ufer": (K0 + KV, K0 + Vector((0, 0, -.02)), 66, .62, K0, 12.0),
        "ganz": ((-7, -24, 32), (1.2, -.2, 19.9), 42, .62, (6, 0, 20), 60.0),
        "oben": ((0, -3, 56), (0, .2, 20), 60, .66, (0, 0, 20), 60.0),
    }
    sc.render.engine = "CYCLES"
    sc.cycles.samples, sc.cycles.use_denoising = PR, True
    sc.cycles.max_bounces, sc.cycles.transmission_bounces, sc.cycles.transparent_max_bounces = 10, 8, 24
    sc.cycles.sample_clamp_indirect = 6
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.render.image_settings.file_format, sc.render.image_settings.quality = "JPEG", 93
    sc.render.use_persistent_data = True
    GLAS = [o for o in sc.objects if o.type == "MESH" and o.data.materials and o.data.materials[0] and o.data.materials[0].name in ("glas", "rund")]
    for b_ in BILDER:
        for o in GLAS:
            o.hide_render = b_ not in ("ganz", "oben")                              # Nahbilder ohne Scheibe dazwischen
        ort_, ziel_, f_, asp, scharf, blende = SICHT[b_]
        co.location = Vector(ort_)
        co.rotation_euler = (Vector(ziel_) - Vector(ort_)).to_track_quat("-Z", "Y").to_euler()
        cam.lens = f_
        cam.dof.use_dof = True
        cam.dof.focus_distance = (Vector(scharf) - Vector(ort_)).length
        cam.dof.aperture_fstop = blende * .01 * 10
        sc.render.resolution_x, sc.render.resolution_y = BR, int(BR * asp)
        sc.render.filepath = ZIEL + "_" + b_ + ".jpg"
        bpy.ops.render.render(write_still=True)
        print("Bild", sc.render.filepath)
