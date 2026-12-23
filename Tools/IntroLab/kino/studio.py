# -*- coding: utf-8 -*-
"""Probeaufnahme einer Film-Ameise in Ruhe: python3 studio.py ZIEL.jpg [K|A|M] [Winkel Grad] [Höhe Grad] [Breite] [Proben] [Zoom] [Blickpunkt z]"""
import math
import numpy as np
import sys

import os
import bpy
HIER = os.path.dirname(os.path.abspath(__file__))
from mathutils import Vector

bpy.ops.wm.read_factory_settings(use_empty=True)
import tier

a = sys.argv[1:] + [None] * 9
ZIEL, ART, W, HO, BR, PR, ZO, BZ = a[0], a[1] or "K", float(a[2] or 50), float(a[3] or 25), int(a[4] or 900), int(a[5] or 48), float(a[6] or 1), float(a[7] or 0)
sc = bpy.context.scene
z = tier.Zoo(sc.collection)
G = {"K": 1.95, "A": 1.0, "M": 1.05}[ART]
ride = .05 * G * 1.45
HIP = [(.0165, -.020, .040), (.020, -.019, .005), (.019, -.018, -.024)]
FUSS = [(.105, .165), (.150, -.010), (.120, -.210)]
gel = []
for k in range(6):
    sd = -1 if k < 3 else 1; p = k % 3
    h = [sd * HIP[p][0] * G, ride + HIP[p][1] * G, HIP[p][2] * G]
    f = [sd * FUSS[p][0] * G, 0, FUSS[p][1] * G]
    m = [(h[0] + f[0]) * .5, ride + (.055 if p < 2 else .060) * G, (h[2] + f[2]) * .5 - (0 if p else -.0) * G]
    gel += [h, m, f]
for sd in (-1, 1):
    b = [sd * .0165 * G, ride + .024 * G, (.115 + .0165) * G]
    e = [sd * .060 * G, ride + .050 * G, .205 * G]
    t = [sd * .070 * G, ride - .012 * G, .300 * G]
    gel += [b, e, t]
e1 = lambda v: tier.B(np.array([v], float))
t = dict(art=ART, g=G, kopf=e1((0, ride, .115 * G)), brust=e1((0, ride, 0)), leib=e1((0, ride - .01, -.17 * G)), auf=e1((0, 1, 0)), vor=e1((0, 0, 1)), kopfvor=e1((0, -.12, 1)), kopfauf=e1((0, 1, .12)),
         gelenke=tier.B(np.array(gel, float))[None], luft=np.zeros((1, 1)))
T = tier.ameise_teile(t)
if ART != "A":
    n0 = np.zeros((1, 1)); of = float(a[8] or 0)
    for sd in (-1, 1):
        T += tier.fluegel_teile(t["brust"], t["vor"], t["auf"], G, ART, sd, n0 + of, n0, n0)
for n, l in T:
    z.setze(n, l)
sc.render.engine = "CYCLES"
c = sc.cycles
c.samples, c.use_denoising, c.max_bounces, c.transparent_max_bounces = PR, True, 6, 40
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
env = w.node_tree.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(HIER + "/../../Deko/quellen/meadow_2.hdr")
bg = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
w.node_tree.links.new(env.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = .8
s = bpy.data.lights.new("s", "SUN"); s.energy, s.angle, s.color = 5, .03, (1, .93, .82)
so = bpy.data.objects.new("s", s); so.rotation_euler = Vector((-.5, .55, -.8)).to_track_quat("-Z", "Y").to_euler(); sc.collection.objects.link(so)
bpy.ops.mesh.primitive_plane_add(size=30); b = tier.Mat("b"); b.b.inputs["Base Color"].default_value = (.32, .28, .23, 1); b.b.inputs["Roughness"].default_value = .8
bpy.context.object.data.materials.append(b.m)
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
zi = Vector((0, BZ, ride)); d = 4.0
co.location = zi + Vector((math.sin(math.radians(W)) * math.cos(math.radians(HO)), math.cos(math.radians(W)) * math.cos(math.radians(HO)), math.sin(math.radians(HO)))) * d
co.rotation_euler = (zi - co.location).to_track_quat("-Z", "Y").to_euler()
cam.angle = 2 * math.atan(.72 * (G / 1.95) / ZO / d); cam.clip_start = .01
sc.render.resolution_x, sc.render.resolution_y = BR, BR * 9 // 16
sc.view_settings.view_transform = "AgX"
sc.render.image_settings.file_format = "JPEG"; sc.render.filepath = ZIEL
bpy.ops.render.render(write_still=True)
