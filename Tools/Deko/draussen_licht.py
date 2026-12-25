# -*- coding: utf-8 -*-
"""Entwurf „wie draußen“: Waldlichtung statt Zimmer, Sonne durch Blätter, Dunst, kein Tisch, Glas nicht zu sehen.
  python3 draussen_licht.py AUSGABE [flach|schnitt|boden] [--breite 900] [--proben 32]
Vorher wie bei bach_spiel.py. Himmelsfoto mossy_forest (Poly Haven, CC0) wird geladen. Die Landschaft geht seitlich und hinten
gespiegelt weiter; vorn bleibt der Schnitt durch die Erde offen, dort sieht man das Nest."""
import os
import sys
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
FOTO = os.path.join(HERE, "quellen", "mossy_forest.hdr")
if not os.path.exists(FOTO):
    r = urllib.request.Request("https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k/mossy_forest_1k.hdr", headers={"User-Agent": "asset-fetch/1.0"})
    open(FOTO, "wb").write(urllib.request.urlopen(r, timeout=180).read())

NATUR = r'''
import math
from mathutils import Euler, Matrix, Vector
for o in list(sc.objects):
    m = o.data.materials[0].name if o.type == "MESH" and o.data.materials and o.data.materials[0] else ""
    if m in ("glas", "holz") or o.type == "LIGHT":
        bpy.data.objects.remove(o)
W_, H_, D_ = S["size"]
Z_ = S["bach"][1]
# Landschaft gespiegelt weiterführen (links, rechts, hinten): am Rand passen Höhe und Bewuchs von selbst zusammen
feld = bpy.data.collections.new("feld")
for o in list(sc.objects):
    feld.objects.link(o)
for i in (-2, -1, 0, 1, 2):
    for j in (0, 1, 2):
        if i == 0 and j == 0:
            continue
        e = bpy.data.objects.new("nachbar", None)
        e.instance_type, e.instance_collection = "COLLECTION", feld
        e.location, e.scale = (i * W_, j * D_, 0), (-1 if i % 2 else 1, -1 if j % 2 else 1, 1)
        sc.collection.objects.link(e)

# Himmel: beleuchtet scharf, im Bild weich wie ein weit entfernter Hintergrund bei einer Makroaufnahme
im = bpy.data.images.load(FOTO)
w, h = im.size
a = np.empty(w * h * 4, np.float32)
im.pixels.foreach_get(a)
a = np.minimum(a.reshape(h, w, 4), 40.0)
f = np.fft.rfft2(a[..., :3], axes=(0, 1))
fy, fx = np.fft.fftfreq(h)[:, None], np.fft.rfftfreq(w)[None]
q = np.sqrt(fx ** 2 + fy ** 2) * w * 1.8 / 360 * 2 * math.pi + 1e-6      # Scheibe mit 1,8 Grad Radius
from scipy.special import j1
a[..., :3] = np.maximum(np.fft.irfft2(f * (2 * j1(q) / q)[..., None], s=(h, w), axes=(0, 1)), 0)
im2 = bpy.data.images.new("weich", w, h, float_buffer=True)
im2.pixels.foreach_set(a.ravel())
nt = sc.world.node_tree
nt.nodes.clear()
tc, mp = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeMapping")
mp.inputs["Rotation"].default_value[2] = math.radians(DREH)
nt.links.new(tc.outputs["Generated"], mp.inputs[0])
env, bg, ow = nt.nodes.new("ShaderNodeTexEnvironment"), nt.nodes.new("ShaderNodeBackground"), nt.nodes.new("ShaderNodeOutputWorld")
env.image = im2
nt.links.new(mp.outputs[0], env.inputs[0])
nt.links.new(env.outputs[0], bg.inputs[0])
lp, mr = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeMapRange")
mr.inputs[3].default_value, mr.inputs[4].default_value = HIMMEL, BILD      # Licht, sichtbares Foto
nt.links.new(lp.outputs["Is Camera Ray"], mr.inputs[0])
nt.links.new(mr.outputs[0], bg.inputs[1])
nt.links.new(bg.outputs[0], ow.inputs[0])

# Sonne von schräg hinten rechts durch ein Blätterdach
ziel = Vector((0, 0, Z_))
von = Vector((16, 12, 24)).normalized()
ld = bpy.data.lights.new("sonne", "SUN")
ld.energy, ld.color, ld.angle = SONNE, (1.0, 0.84, 0.62), math.radians(1.2)
o = bpy.data.objects.new("sonne", ld)
o.rotation_euler = von.to_track_quat("Z", "Y").to_euler()
sc.collection.objects.link(o)
bpy.ops.mesh.primitive_plane_add(size=260, location=ziel + von * 70, rotation=von.to_track_quat("Z", "Y").to_euler())
dach = bpy.context.object
for n in ("visible_camera", "visible_diffuse", "visible_glossy", "visible_transmission", "visible_volume_scatter"):
    setattr(dach, n, n == "visible_volume_scatter")
m = bpy.data.materials.new("dach")
m.use_nodes = True
t = m.node_tree
t.nodes.clear()
co_, vo, no, ad, ra = (t.nodes.new(k) for k in ("ShaderNodeTexCoord", "ShaderNodeTexVoronoi", "ShaderNodeTexNoise", "ShaderNodeMath", "ShaderNodeMapRange"))
vo.inputs["Scale"].default_value, no.inputs["Scale"].default_value = 0.42, 0.10
t.links.new(co_.outputs["Object"], vo.inputs["Vector"])
t.links.new(co_.outputs["Object"], no.inputs["Vector"])
ad.operation = "MULTIPLY_ADD"
t.links.new(vo.outputs["Distance"], ad.inputs[0])
ad.inputs[1].default_value = 0.35
t.links.new(no.outputs[0], ad.inputs[2])
t.links.new(ad.outputs[0], ra.inputs[0])
ra.inputs[1].default_value, ra.inputs[2].default_value = 0.56, 0.62
tr, ou = t.nodes.new("ShaderNodeBsdfTransparent"), t.nodes.new("ShaderNodeOutputMaterial")
mi = t.nodes.new("ShaderNodeMix")
mi.data_type = "RGBA"
mi.inputs["A"].default_value = (0.03, 0.05, 0.015, 1) if "A" in mi.inputs else None
for s_ in mi.inputs:
    if s_.type == "RGBA":
        s_.default_value = (0.05, 0.08, 0.02, 1) if s_.name == "A" else (1, 1, 1, 1)
t.links.new(ra.outputs[0], mi.inputs[0])
t.links.new(next(x for x in mi.outputs if x.type == "RGBA"), tr.inputs[0])
t.links.new(tr.outputs[0], ou.inputs[0])
dach.data.materials.append(m)

# Weiches Himmelslicht von vorn auf den Schnitt durch die Erde, sonst liegt das Nest im Gegenlicht
ld = bpy.data.lights.new("vorn", "AREA")
ld.energy, ld.color, ld.size = VORN, (1.0, 0.93, 0.82), 40.0
o = bpy.data.objects.new("vorn", ld)
o.location = (-20, -60, Z_ + 12)
o.rotation_euler = (o.location - Vector((0, 0, Z_ - 8))).to_track_quat("Z", "Y").to_euler()
o.visible_camera = o.visible_glossy = False
sc.collection.objects.link(o)

if DUNST:
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, D_ * 0.5 + 125, Z_ + 20), scale=(400, 240, 90))
    du = bpy.context.object
    m = bpy.data.materials.new("dunst")
    m.use_nodes = True
    m.node_tree.nodes.clear()
    vs, ou = m.node_tree.nodes.new("ShaderNodeVolumeScatter"), m.node_tree.nodes.new("ShaderNodeOutputMaterial")
    vs.inputs["Density"].default_value, vs.inputs["Anisotropy"].default_value = DUNST, 0.6
    vs.inputs["Color"].default_value = (1.0, 0.97, 0.88, 1)
    m.node_tree.links.new(vs.outputs[0], ou.inputs["Volume"])
    du.data.materials.append(m)
'''


def zahl(name, d):
    if name in sys.argv:
        i = sys.argv.index(name)
        v = float(sys.argv[i + 1])
        del sys.argv[i:i + 2]
        return v
    return d


KOPF = dict(FOTO=FOTO, DREH=zahl("--dreh", 50.0), SONNE=zahl("--sonne", 34.0), HIMMEL=zahl("--himmel", 1.7),
            BILD=zahl("--bild", 1.5), VORN=zahl("--vorn", 25000.0), DUNST=zahl("--dunst", 0.00004))
quell = open(os.path.join(HERE, "bach_spiel.py"), encoding="utf-8").read()
stelle = "exec(compile(schluss, \"bild.py\", \"exec\"), g)"
assert quell.count(stelle) == 1
SICHT = '''"flach": ((-1.5, -13.5, Z_ + 3.6), (0.6, 2.0, Z_ + 1.5), 36, 0.5625),
    "schnitt": ((-3, -52, Z_ + 7), (0, 0, Z_ - 5.5), 50, 0.62), "boden": ((-4.4, -5.6, Z_ + 1.1), (-1.0, 2.0, Z_ + 1.0), 32, 0.5625),
'''
quell = quell.replace(stelle, '''g.update(KOPF)
exec(NATUR, g)
schluss = schluss.replace("sc.render.engine =", "VIEWS.update({" + SICHT + "})\\nSCHARF = dict(flach=(13.0, 14.0), boden=(5.5, 14.0))\\nsc.render.engine =", 1).replace("SCHARF = {", "_alt = {")
''' + stelle)
exec(compile(quell, "bach_spiel.py", "exec"), {"__name__": "x", "__file__": os.path.join(HERE, "bach_spiel.py"), "NATUR": NATUR, "KOPF": KOPF, "SICHT": SICHT})
