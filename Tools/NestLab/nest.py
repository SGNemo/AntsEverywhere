# -*- coding: utf-8 -*-
"""Nest-Ansichten ohne Unreal (Blender Cycles): python3 nest.py AUSGABE ANSICHT [--nest ORDNER] [--breite 1200] [--proben 48] [--art offen|schale|ganz] (Ansicht: nest, kammer, innen, sicht, ganz)
Vorher: Tools/Deko (quellen_laden, backen, biotop_backen, build/dekoszene out/nest 0 400 bach) und
build/nestlab rechnen KOLONIE.sav 300 5 2, dann build/nestlab zeigen KOLONIE.sav ORDNER. Immer nur ein Lauf zugleich (Speicher)."""
import json
import math
import os
import shutil
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
DEKO = os.path.normpath(os.path.join(HIER, "..", "Deko"))
arg = sys.argv[1:]


def opt(name, d):
    if name in arg:
        i = arg.index(name)
        v = arg[i + 1]
        del arg[i:i + 2]
        return type(d)(v)
    return d


BR, PR, NEST, ART = opt("--breite", 1200), opt("--proben", 48), opt("--nest", "out/a"), opt("--art", "offen")
ZI, NR, LICHTER, RAUM, HELL = opt("--zimmer", -1.0), opt("--kammer", -1), opt("--lampen", 1.0), opt("--raum", 0.35), opt("--hell", 0.0)
PROBE = opt("--probe", "")
SCHEIN = opt("--schein", 1.0)
SCHNELL, KRUEMEL = opt("--schnell", 0), opt("--kruemel", 1)
ORT, BLICK = opt("--ort", ""), opt("--blick", "")
ZIEL, WAS = os.path.abspath(arg[0]), arg[1]
NJ = json.load(open(os.path.join(NEST, "nest.json")))
SZ = os.path.join(NEST, "szene_" + ART)
os.makedirs(SZ, exist_ok=True)
for f in os.listdir(os.path.join(DEKO, "out", "nest")):
    shutil.copy(os.path.join(DEKO, "out", "nest", f), SZ)
for e in "pnwi":
    shutil.copy(os.path.join(NEST, {"ganz": "ganz", "schale": "schale"}.get(ART, "offen") + "_%s.bin" % e), os.path.join(SZ, "sand_%s.bin" % e))
sys.argv = ["bild.py", ZIEL, "x", "--szene", SZ]
kopf = open(os.path.join(DEKO, "bild.py"), encoding="utf-8").read().split('cam = bpy.data.cameras.new("c")')[0]
kopf = kopf.replace('S = json.load(open(os.path.join(SZENE, "szene.json")))', 'S = json.load(open(os.path.join(SZENE, "szene.json")))\nS["ants"] = []')
if WAS in ("kammer", "innen", "sicht") or SCHNELL:               # aus der Nähe sieht man die Oberfläche nicht: Deko weglassen
    kopf = kopf.replace('S["ants"] = []', 'S["ants"], S["inst"], S["aphids"] = [], [], []')
if ART == "offen" and WAS != "sicht" and os.path.exists(os.path.join(NEST, "lose.bin")):   # Krümel und Steinchen auf der Bruchfläche (Deko/Bruch.cpp)
    kopf = kopf.replace('S["ants"] = []', 'S["ants"] = []', 1).replace('S = json.load(open(os.path.join(SZENE, "szene.json")))', 'S = json.load(open(os.path.join(SZENE, "szene.json")))\nS["inst"] = [q for q in S["inst"] if STEHT(q)] + LOSE', 1)
    kopf = kopf.replace('S["inst"], S["aphids"] = [], [], []', 'S["inst"], S["aphids"] = [], LOSE, []')
LOSE = []
if os.path.exists(os.path.join(NEST, "lose.bin")):
    import numpy as _np
    LOSE = [[int(r[0])] + r[1:] for r in _np.fromfile(os.path.join(NEST, "lose.bin"), _np.float32).reshape(-1, 10).tolist()]
def steht(q, d={}):
    """Wie im Spiel (UAntDekoComponent::FollowGround): Was auf abgestochener Erde stand, fehlt."""
    if not d:
        import numpy as _np
        r = json.load(open(os.path.join(NEST, "wand.json")))["rand"]
        d.update(x=r[2], z=r[0], u=round((r[3] - r[2]) * 10), tief=_np.fromfile(os.path.join(NEST, "oeffnung.bin"), _np.int16))
        d["tief"] = d["tief"].reshape(-1, d["u"]) / 640.0
    u, y = int((q[1] - d["x"]) * 10), int(q[2] * 10)
    return not (0 <= u < d["u"] and 0 <= y < len(d["tief"])) or q[3] - d["z"] > d["tief"][y][u]


g = {"STEHT": steht, "LOSE": LOSE, "__name__": "bild", "__file__": os.path.join(DEKO, "bild.py")}
sys.path.insert(0, DEKO)
exec(compile(kopf, "bild.py", "exec"), g)
import bpy  # noqa: E402
import numpy as np  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402
sys.path.insert(0, os.path.join(HIER, "..", "IntroLab", "kino"))
import tier  # noqa: E402

sc = g["sc"]


def B(p):
    return Vector((p[0], p[2], p[1]))


# ---- Tiere: Formen und Lagen aus dem Spiel
def brut_mat(name, farbe, ss, rau):
    m = tier.Mat(name)
    tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    c = m.mix(m.math("MULTIPLY", m.noise(tc, 13, 4, .6), .8), farbe, tuple(x * .62 for x in farbe))
    # Masken aus dem Spiel (BROOD_HLSL): Rot = Darm (Larve) oder Kotfleck (Kokon), Alpha = Kopfkapsel der Larve
    v = m.n("ShaderNodeVertexColor")
    v.layer_name = "Maske"
    r = m.n("ShaderNodeSeparateColor")
    m.l(v.outputs["Color"], r.inputs[0])
    if name == "larve":
        c = m.mix(m.math("MULTIPLY", r.outputs[0], .6), c, (.24, .15, .075))
        c = m.mix(v.outputs["Alpha"], c, (.42, .27, .12))
    elif name == "kokon":
        c = m.mix(r.outputs[0], c, (.05, .035, .025))
    m.l(c, m.b.inputs["Base Color"])
    m.b.inputs["Subsurface Weight"].default_value = .8
    m.b.inputs["Subsurface Radius"].default_value = (1, .62, .36)
    m.b.inputs["Subsurface Scale"].default_value = ss
    m.l(m.math("ADD", m.math("MULTIPLY", m.noise(tc, 21, 3, .6), .4), rau - .2), m.b.inputs["Roughness"])
    m.b.inputs["Specular IOR Level"].default_value = .45
    return m.m


honig = tier.Mat("honig")
honig.b.inputs["Base Color"].default_value = (.95, .62, .22, 1)
honig.b.inputs["Transmission Weight"].default_value = .9
honig.b.inputs["Roughness"].default_value = .05
M_ANT, M_GLIED = tier.chitin("spiel_panzer"), tier.chitin("spiel_glied", True)
M_BRUT = {"Ei": brut_mat("ei", (.74, .68, .54), .03, .28), "Larve": brut_mat("larve", (.80, .68, .47), .05, .34), "Kokon": brut_mat("kokon", (.56, .43, .26), .04, .62)}
GLIED = ("Oberschenkel", "Schiene", "Fuss", "Fuehlerschaft", "Fuehlergeissel", "MandibelLinks", "MandibelRechts")
tiere = bpy.data.collections.new("tiere")
sc.collection.children.link(tiere)
for t in NJ["teile"]:
    n = t["name"]
    if t["gruppe"] in (3, 4) or n.startswith(("Fern", "Winzig", "Blattlaus", "Beute", "Kot", "Schimmel", "Fliege", "Insekt", "Mehlwurm", "Grille", "Kaefer")):
        continue
    lies = lambda e, typ, k: np.fromfile(os.path.join(NEST, "t_%s_%s.bin" % (n, e)), typ).reshape(-1, k)
    mat = M_BRUT.get(n) or (honig.m if t["gruppe"] == 2 else M_GLIED if n in GLIED else M_ANT)
    me = tier.netz(n, lies("p", np.float32, 3), lies("i", np.int32, 3), lies("n", np.float32, 3), lies("c", np.float32, 4), [mat])
    for x in lies("x", np.float32, 16):
        f, u = B(x[3:6]).normalized(), B(x[6:9]).normalized()
        u = (u - f * u.dot(f)).normalized()     # wie im Spiel rechtwinklig, sonst stehen Fühler und Beine schief
        s = B(np.cross(x[6:9], x[3:6]))
        s.normalize()
        M = Matrix.Identity(4)
        M.col[0], M.col[1], M.col[2] = (*s * x[9], 0), (*f * x[11], 0), (*u * x[10], 0)
        M.col[3] = (*B(x[:3]), 1)
        o = bpy.data.objects.new(n, me)
        o.matrix_world = M
        tiere.objects.link(o)

erde = bpy.data.objects["sand"]


def wurzelstoff():      # Farbe wie WURZEL_HLSL (ae_deko.py)
    m = bpy.data.materials.new("wurzel")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value = (.23, .17, .11, 1), .85
    return m


KAM = [k for k in NJ["kammern"] if k["gegraben"] > 40]
if ART == "offen" and WAS != "sicht" and os.path.exists(os.path.join(NEST, "wurzel_i.bin")):
    wz = lambda e, typ, k: np.fromfile(os.path.join(NEST, "wurzel_%s.bin" % e), typ).reshape(-1, k)
    wp, wi, wu = wz("p", np.float32, 3)[:, [0, 2, 1]], wz("i", np.int32, 3)[:, ::-1], wz("u", np.float32, 2)
    wm = bpy.data.meshes.new("wurzeln")
    wm.from_pydata(wp.tolist(), [], wi.tolist())
    wm.uv_layers.new().data.foreach_set("uv", wu[wi.ravel()].ravel())
    wm.polygons.foreach_set("use_smooth", [True] * len(wi))
    wm.materials.append(wurzelstoff())
    sc.collection.objects.link(bpy.data.objects.new("wurzeln", wm))
print("Kammern", [(k["nr"], [round(x, 2) for x in k["m"]], k["tiere"]) for k in KAM], "Königin", NJ["koenigin"])

# ---- Krümel auf Boden und Wänden der geöffneten Räume
if KRUEMEL and WAS != "ganz":
    me = erde.data
    P = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", P)
    P = P.reshape(-1, 3)
    N = np.empty(len(me.polygons) * 3, np.float32)
    me.polygons.foreach_get("normal", N)
    N = N.reshape(-1, 3)
    I = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", I)
    C = P[I.reshape(-1, 3)]
    z = max(KAM, key=lambda k: k["tiere"]) if NR < 0 else next(k for k in KAM if k["nr"] == NR)
    mitte = np.array(B(z["m"])) if WAS in ("kammer", "innen", "sicht") else np.array((0, -2, (NJ["oben"] + NJ["unten"]) / 2))
    weit = 4.2 if WAS in ("kammer", "innen", "sicht") else 30
    F = np.linalg.norm(np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0]), axis=1) / 2
    nah_ = (np.linalg.norm(C.mean(1) - mitte, axis=1) < weit) & (C[:, :, 1].mean(1) > -g["d"] / 2 + .06) & (C[:, :, 2].mean(1) < NJ["oben"] - .2)
    C, N, F = C[nah_], N[nah_], F[nah_]
    rng = np.random.default_rng(3)
    boden = g["soil_mat"]("korn_erde") if g["soil_mat"].__code__.co_argcount else None
    zahl = min(int(F.sum() * (420 if WAS in ("kammer", "innen", "sicht") else 60)), 160000 if WAS in ("kammer", "innen", "sicht") else 220000)
    from mathutils import noise
    for s_ in range(6):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2 if WAS in ("kammer", "innen", "sicht") else 1, radius=1)
        korn = bpy.context.object
        for v in korn.data.vertices:
            v.co *= .8 + .55 * noise.noise(v.co * 1.1 + Vector((s_ * 7, 0, 0))) + .2 * noise.noise(v.co * 3 + Vector((s_ * 3, 0, 0)))
            v.co.z *= .75
        for q in korn.data.polygons:
            q.use_smooth = True
        korn.data.materials.append(boden)
        n = zahl // 6
        w_ = rng.choice(len(F), n, p=F / F.sum())
        u = rng.random((n, 2))
        u[u.sum(1) > 1] = 1 - u[u.sum(1) > 1]
        o_ = C[w_, 0] + u[:, :1] * (C[w_, 1] - C[w_, 0]) + u[:, 1:] * (C[w_, 2] - C[w_, 0])
        gr = np.clip(rng.lognormal(math.log(.011 if WAS in ("kammer", "innen", "sicht") else .02), .5, n), .004, .05)
        # Träger: je Korn ein kleines Dreieck, Größe = Wurzel der Fläche (Flächen-Instanzen)
        t1 = rng.normal(size=(n, 3))
        nn = N[w_]
        t1 -= (t1 * nn).sum(1, keepdims=True) * nn
        t1 /= np.linalg.norm(t1, axis=1, keepdims=True)
        t2 = np.cross(nn, t1)
        a_ = gr[:, None] * 1.52
        o_ += nn * gr[:, None] * .25
        V = np.stack([o_ + a_ * t1, o_ - a_ * .5 * t1 + a_ * .866 * t2, o_ - a_ * .5 * t1 - a_ * .866 * t2], 1).reshape(-1, 3)
        tm = bpy.data.meshes.new("traeger")
        tm.from_pydata(V.tolist(), [], np.arange(n * 3).reshape(-1, 3).tolist())
        to = bpy.data.objects.new("traeger", tm)
        sc.collection.objects.link(to)
        to.instance_type, to.use_instance_faces_scale = "FACES", True
        to.show_instancer_for_render = to.show_instancer_for_viewport = False
        korn.parent = to

# ---- Licht: Zimmer dunkel, warmes Licht in den Kammern
wdim = 1.0 if ZI < 0 and WAS == "ganz" and ART == "ganz" else (ZI if ZI >= 0 else RAUM)
for o in sc.objects:
    if o.type == "LIGHT":
        o.data.energy *= wdim
g["mr"].inputs[3].default_value *= wdim
g["mr"].inputs[4].default_value *= wdim * .55


def lampe(ort, watt, farbe, groesse):
    ld = bpy.data.lights.new("warm", "POINT")
    ld.energy, ld.color, ld.shadow_soft_size = watt, farbe, groesse
    o = bpy.data.objects.new("warm", ld)
    o.location = ort
    o.visible_camera = o.visible_glossy = o.visible_transmission = False
    sc.collection.objects.link(o)
    return o


if ART != "ganz":
    for k in KAM:
        m, h = B(k["m"]), k["halb"]
        lampe(m + Vector((0, -h[2] * .5, h[1] * .55)), (42 if WAS == "nest" else 0) * LICHTER, (1, .74, .48), .2)

def flaeche(ort, ziel, watt, farbe, gr, streu=math.pi):
    ld = bpy.data.lights.new("schein", "AREA")
    ld.energy, ld.color, ld.size = watt, farbe, gr
    ld.spread = streu
    o = bpy.data.objects.new("schein", ld)
    o.location, o.rotation_euler = ort, (Vector(ziel) - Vector(ort)).to_track_quat("-Z", "Y").to_euler()
    o.visible_camera = o.visible_transmission = False
    o.visible_glossy = WAS in ("kammer", "innen")          # sonst spiegelt sich die Fläche in der Scheibe
    sc.collection.objects.link(o)


# ---- Kamera
cam = bpy.data.cameras.new("c")
co = bpy.data.objects.new("c", cam)
sc.collection.objects.link(co)
sc.camera = co
cam.clip_start = .02
oben, unten = NJ["oben"], NJ["unten"]
asp = 9 / 16
if ORT:
    loc, tgt = Vector([float(x) for x in ORT.split(",")]), Vector([float(x) for x in BLICK.split(",")])
    cam.lens, blende = 30, 28
    for o in sc.objects:      # draußen steht keine Scheibe
        if o.type == "MESH" and any(m and "glas" in m.name.lower() for m in o.data.materials):
            o.hide_render = True
elif WAS == "ganz":
    loc, tgt, cam.lens, blende = Vector((4, -62, oben - 2)), Vector((0, 0, oben - 7.6)), 50, 0
elif WAS == "nest":
    z = (oben + unten) / 2
    loc, tgt, cam.lens, blende = Vector((5.5, -33, z + 4.0)), Vector((.3, -1, z + .7)), 40, 10
    sc.view_settings.exposure += .7
else:
    k = next((k for k in KAM if k["nr"] == NR), None) or max(KAM, key=lambda k: k["tiere"])
    m, h = B(k["m"]), k["halb"]
    loc, tgt, cam.lens, blende = m + Vector((.8, -h[2] - 3.4, .75)), m + Vector((0, 0, -.12)), 45, 9
if WAS == "innen":            # Kamera steht wirklich in der Kammer: Platz mit den meisten Tieren in Sicht suchen
    bpy.context.view_layer.update()
    from mathutils.bvhtree import BVHTree
    baum = BVHTree.FromObject(erde, bpy.context.evaluated_depsgraph_get())
    brust = [o.matrix_world.translation.copy() for o in tiere.objects if o.name.startswith(("Brust", "KoeniginBrust"))]
    brut = [o.matrix_world.translation.copy() for o in tiere.objects if o.name.startswith(("Ei", "Larve", "Kokon"))]
    frei = lambda p, q: baum.ray_cast(p, q - p, (q - p).length)[0] is None
    rand_ = lambda p, r: (lambda t: t[3] if t[0] else 9.0)(baum.ray_cast(p, r))
    best = (-1,)
    for kk in KAM if NR < 0 else [k]:
        z_ = B(kk["m"])
        if min(rand_(z_, Vector(r)) for r in ((0, 0, 1), (0, 0, -1), (1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0))) < .06:
            continue
        for w_ in range(24):
            r = Vector((math.cos(w_ * math.pi / 12), math.sin(w_ * math.pi / 12), .12))
            p = z_ + r * min(1.3, .82 * rand_(z_, r))
            if min(rand_(p, Vector(q)) for q in ((0, 0, 1), (0, 0, -1), (1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0))) < .05 or min((b - p).length for b in brust + brut) < .22:
                continue
            blick = (z_ - r * .3 - p + Vector((0, 0, -.12))).normalized()
            wert = 0
            for q, g_ in [(b, 1.0) for b in brust] + [(b, .7) for b in brut]:
                e = q - p
                if .3 < e.length < 2.2 and e.normalized().dot(blick) > .82 and frei(p, q):
                    wert += g_ if wert < 14 else -.3
            wert += min(1.5, (z_ - p).length)
            if wert > best[0]:
                best = (wert, p, blick, z_, kk["nr"])
    print("Innen: Kammer", best[4], "Wert", round(best[0], 1))
    loc, z_ = best[1], best[3]
    vorn = sorted((q for q in brust if (q - loc).normalized().dot(best[2]) > .85 and .3 < (q - loc).length < 2.2 and frei(loc, q)), key=lambda q: (q - loc).length)
    tgt = loc + best[2] * ((vorn[len(vorn) // 3] - loc).length if vorn else .8)
    cam.lens, blende = 20, 14
    for o in sc.objects:
        if o.type == "LIGHT":
            o.hide_render = True
    hoch_ = z_ + Vector((0, 0, .7 * min(.5, rand_(z_, Vector((0, 0, 1))))))
    lampe(hoch_ - best[2] * .1, 26 * LICHTER, (1, .76, .52), .12)
    fern = min(.8, .7 * rand_(z_, best[2]))
    lampe(z_ + best[2] * fern + Vector((0, 0, .08)), 9 * LICHTER, (1, .62, .34), .10)
    seite = best[2].cross(Vector((0, 0, 1))).normalized()
    lampe(loc + seite * .5 * min(.4, rand_(loc, seite)) + Vector((0, 0, .06)), 11 * LICHTER, (1, .86, .70), .12)
    cam.clip_start = .01
if WAS == "sicht":            # Kamera sitzt auf einer Ameise, Lage aus dem Spiel (AntRideCam.h)
    q = NJ["sicht"]
    loc, vorn_, oben_ = B(q["pos"]), B(q["fwd"]), B(q["up"])
    tgt, blende = loc + vorn_ * q["scharf"], 50
    cam.lens, cam.clip_start = 18 / math.tan(math.radians(q["fov"] / 2)), .02
    for o in sc.objects:
        if o.type == "LIGHT":
            o.hide_render = True
    seite = vorn_.cross(oben_).normalized()
    lampe(loc + oben_ * .08 + seite * .12, 7 * LICHTER, (1, .8, .6), .04)
    lampe(loc + oben_ * .25 + vorn_ * .9 - seite * .2, 12 * LICHTER, (1, .62, .34), .1)
    for k in KAM:
        lampe(B(k["m"]) + Vector((0, 0, k["halb"][1] * .4)), 14 * LICHTER, (1, .66, .38), .12)
    sc.view_settings.exposure += .5
co.location = loc
co.rotation_euler = (tgt - loc).to_track_quat("-Z", "Y").to_euler()
if WAS == "sicht":
    z = -vorn_.normalized()
    x = oben_.cross(z).normalized()
    co.rotation_euler = Matrix((x, z.cross(x), z)).transposed().to_euler()
if blende:
    cam.dof.use_dof = True
    cam.dof.focus_distance, cam.dof.aperture_fstop = (tgt - loc).length, blende * .1
if WAS == "innen":
    sc.view_settings.exposure += .5
elif WAS == "kammer":           # warmer Schein von links oben, kühler Gegenschein von rechts: Formen statt Schwarz
    e = (tgt - loc).length
    flaeche(tgt + Vector((-.35, -1.5, 1.15)), tgt + Vector((0, .3, 0)), 62 * SCHEIN, (1, .79, .56), .7, 1.1)
    flaeche(loc + Vector((e * .9, e * .45, e * .30)), tgt, 14 * SCHEIN, (.62, .78, 1), 1.5)
    flaeche(loc + Vector((-e * .5, 0, e * .3)), tgt, 22 * SCHEIN, (1, .80, .58), 2.5)
    lampe(m + Vector((h[0] * .45, h[2] * .1, h[1] * .7)), 1.6, (1, .66, .38), .08)
    sc.view_settings.exposure += .5
elif ART != "ganz":
    flaeche((-13, -20, (oben + unten) / 2 + 9), (0, 0, (oben + unten) / 2 + 2), 3000 * SCHEIN, (1, .80, .60), 5)
c = sc.cycles
if BR < 1100:
    sc.render.use_simplify, c.texture_limit_render = True, '1024'
sc.render.engine = "CYCLES"
c.samples, c.use_denoising, c.max_bounces, c.transparent_max_bounces = PR, True, 6, 16
c.use_adaptive_sampling, c.adaptive_threshold = True, .03
sc.view_settings.view_transform, sc.view_settings.look = "AgX", "AgX - Medium High Contrast"
sc.view_settings.exposure += HELL
sc.render.resolution_x, sc.render.resolution_y = BR, int(BR * asp)
sc.render.image_settings.file_format, sc.render.image_settings.quality = "JPEG", 92
sc.render.filepath = ZIEL + ".jpg"
if PROBE:                     # Datei mit eigenen Einstellungen, rendert selbst (zum Nachstellen von Licht und Kamera)
    exec(compile(open(PROBE, encoding="utf-8").read(), PROBE, "exec"))
    sys.exit()
bpy.ops.render.render(write_still=True)
print("Bild", ZIEL + ".jpg")
