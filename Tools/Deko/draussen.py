# -*- coding: utf-8 -*-
"""Tut so, als stünde alles draußen im Wald: kein Glas, kein Tisch, kein Zimmer (läuft in der Szene von bach_spiel.py --draussen 1).
Ringsum steht das Biotop gespiegelt noch einmal, so geht der Boden ohne Kante weiter. Himmel: Poly Haven mossy_forest (CC0).
Nur Prüfstand für die Formen und Farben, im Spiel ändert sich dadurch nichts."""
weg = [o for o in bpy.data.objects if o.type == "LIGHT" or o.type == "MESH" and any(m and m.name.split(".")[0] in ("glas", "kante", "holz") for m in o.data.materials)]
for o in weg:
    bpy.data.objects.remove(o)
breit, _, tiefe = S["size"]
KLEIN = ("V_SM_Krume", "V_SM_Koerner", "V_SM_Teppich", "V_SM_Nadel")
alle = [o for o in bpy.data.objects if o.type == "MESH" and not o.data.name.startswith(KLEIN)]
for sx, sy in ((-1, 0), (1, 0), (0, 1), (-1, 1), (1, 1)):
    M = Matrix.Translation((sx * breit, sy * tiefe, 0)) @ Matrix.Diagonal((-1 if sx else 1, -1 if sy else 1, 1, 1))
    for o in alle:
        k = bpy.data.objects.new("spiegel", o.data)
        k.matrix_world = M @ o.matrix_world
        sc.collection.objects.link(k)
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
