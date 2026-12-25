# -*- coding: utf-8 -*-
"""Tut so, als stünde alles draußen im Wald: kein Glas, kein Tisch, kein Zimmer (läuft in der Szene von bach_spiel.py --draussen 1).
Ringsum steht die Landschaft aus dem Spiel (Deko/Umland.cpp: links, rechts, hinten), vorn bleibt der Schnitt durch die Erde frei.
Himmel: Poly Haven mossy_forest (CC0). Nur Prüfstand für die Formen und Farben, im Spiel ändert sich dadurch nichts."""
weg = [o for o in bpy.data.objects if o.type == "LIGHT" or o.type == "MESH" and any(m and m.name.split(".")[0] in ("glas", "kante", "holz") for m in o.data.materials)]
for o in weg:
    bpy.data.objects.remove(o)
import json as _json
umland = _json.load(open(os.path.join(SZENE, "umland.json")))
sandstoff = bpy.data.meshes["sand"].materials[0]
for seite in range(3):
    up_, ut_ = (np.fromfile(os.path.join(SZENE, "umland%d_%s.bin" % (seite, k)), t).reshape(-1, 3) for k, t in (("p", np.float32), ("i", np.int32)))
    me = bpy.data.meshes.new("umland")
    me.from_pydata(up_[:, [0, 2, 1]].tolist(), [], ut_[:, ::-1].tolist())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.materials.append(sandstoff)
    o = bpy.data.objects.new("umland", me)
    sc.collection.objects.link(o)
    for q in umland[seite]:
        name, key = S["meshes"][q[0]]
        if key not in mats:
            mats[key] = deko_mat(key)
        up = Vector((q[4], q[6], q[5])).normalized()
        rot = Vector((0, 0, 1)).rotation_difference(up).to_matrix().to_4x4() @ Matrix.Rotation(q[7], 4, "Z")
        me = bpy.data.meshes["V_" + name]
        k = key
        if key in HOLZ:
            if HOLZ[key] not in mats:
                mats[HOLZ[key]] = deko_mat(HOLZ[key])
            while len(me.materials) < 2:
                me.materials.append(None)
            me.materials[1], k = mats[key], HOLZ[key]
        add(me, Matrix.Translation(B(q[1:4])) @ rot @ Matrix.Scale(q[8], 4), mats[k])
boden_ = bpy.data.meshes.new("waldboden")
zb = S["origin"][1] - 0.45
boden_.from_pydata([(-300, -300, zb), (300, -300, zb), (300, 60, zb), (-300, 60, zb)], [], [(0, 1, 2, 3)])
boden_.materials.append(sandstoff)
sc.collection.objects.link(bpy.data.objects.new("waldboden", boden_))
wd = bpy.data.worlds.new("wald")
sc.world = wd
wd.use_nodes = True
hg = next(n for n in wd.node_tree.nodes if n.type == "BACKGROUND")
en, mp, tc = (wd.node_tree.nodes.new("ShaderNode" + n) for n in ("TexEnvironment", "Mapping", "TexCoord"))
en.image = bpy.data.images.load(os.path.join(HERE, "quellen", "mossy_forest.hdr"))
mp.inputs["Rotation"].default_value = (0, 0, math.radians(DREH))
for a, b in ((tc.outputs["Generated"], mp.inputs[0]), (mp.outputs[0], en.inputs[0]), (en.outputs[0], hg.inputs[0])):
    wd.node_tree.links.new(a, b)
hg.inputs[1].default_value = 1.0
light("SUN", Vector((26, -13, 27)), Vector((0, 0, 0)), 6.0, (1.0, 0.86, 0.66), angle=math.radians(1.5))      # Nachmittagssonne von rechts vorn
