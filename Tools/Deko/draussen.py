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
def teile_stellen(liste):
    for q in liste:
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
        add(me, Matrix.Translation(B(q[1:4])) @ rot @ Matrix.Scale(q[8], 4), mats[k], q[9])
weg_felder = {0: (0, 4, 6), 1: (1, 5, 7), 2: (2, 4, 5), 3: (3, 6, 7)}[globals().get("WANDSEITE", 3)] if not globals().get("ALLE_FELDER") else ()  # auf der Kameraseite bleiben Feld und Ecken weg
for seite in [k for k in range(8) if k not in weg_felder and umland[k]]:
    up_, ut_ = (np.fromfile(os.path.join(SZENE, "umland%d_%s.bin" % (seite, k)), t).reshape(-1, 3) for k, t in (("p", np.float32), ("i", np.int32)))
    me = bpy.data.meshes.new("umland")
    me.from_pydata(up_[:, [0, 2, 1]].tolist(), [], ut_[:, ::-1].tolist())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    un_ = np.fromfile(os.path.join(SZENE, "umland%d_n.bin" % seite), np.float32).reshape(-1, 3)
    nass_ = np.zeros((len(up_), 3), np.float32)
    nass_[:, 0] = 0.45 * np.clip((0.75 - un_[:, 1]) / 0.4, 0, 1)      # Erdabbruch feucht wie im Becken (AntDekoComponent.cpp)
    me.attributes.new("wet", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", nass_.ravel())
    me.materials.append(sandstoff)
    o = bpy.data.objects.new("umland", me)
    sc.collection.objects.link(o)
    teile_stellen(umland[seite])
# Erdwand auf der Kameraseite (Deko/Erdwand.cpp) mit den Bildern von M_Erdwand
def wandstoff():
    m = bpy.data.materials.new("erdwand")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    def bild(n, farbig):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(os.path.join(HERE, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Texturen", "Erdwand_%s.jpg" % n))
        t.image.colorspace_settings.name = "sRGB" if farbig else "Non-Color"
        t.interpolation = "Cubic"
        return t
    # Um Kanten und in Löcher läuft das Bild weiter wie in ERDWAND_HLSL: Eckwert hang = Steigung nach rechts und unten, Überstand in cm
    L0 = nt.links.new
    def r0(op, *ein):
        q = nt.nodes.new("ShaderNodeMath"); q.operation = op
        for i_, v in enumerate(ein):
            if isinstance(v, (int, float)): q.inputs[i_].default_value = v
            else: L0(v, q.inputs[i_])
        return q.outputs[0]
    at, se, uv0, su = nt.nodes.new("ShaderNodeAttribute"), nt.nodes.new("ShaderNodeSeparateXYZ"), nt.nodes.new("ShaderNodeUVMap"), nt.nodes.new("ShaderNodeSeparateXYZ")
    at.attribute_name = "hang"
    L0(at.outputs["Vector"], se.inputs[0]); L0(uv0.outputs[0], su.inputs[0])
    hx, ht, steht = se.outputs
    ax, az = r0("POWER", r0("ABSOLUTE", hx), 4.0), r0("POWER", r0("ABSOLUTE", ht), 4.0)
    summe = r0("ADD", r0("ADD", ax, az), 1.0)
    def verschoben(du, dv):
        k = nt.nodes.new("ShaderNodeCombineXYZ"); L0(r0("ADD", su.outputs[0], du), k.inputs[0]); L0(r0("ADD", su.outputs[1], dv), k.inputs[1])
        t = bild("Farbe", True); L0(k.outputs[0], t.inputs[0])
        return t.outputs[0]
    def misch(f, a, b_):
        q = nt.nodes.new("ShaderNodeMix"); q.data_type = "RGBA"; L0(f, q.inputs[0]); L0(a, q.inputs[6]); L0(b_, q.inputs[7])
        return q.outputs[2]
    seite_ = misch(r0("DIVIDE", ax, r0("ADD", 1.0, ax)), verschoben(0.0, 0.0), verschoben(r0("DIVIDE", r0("MULTIPLY", r0("SIGN", hx), steht), 64.0), 0.0))
    L0(misch(r0("DIVIDE", az, summe), seite_, verschoben(0.0, r0("DIVIDE", r0("MULTIPLY", r0("SIGN", ht), steht), -48.0))), b.inputs["Base Color"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(bild("Normal", False).outputs[0], nm.inputs["Color"])
    nt.links.new(nm.outputs[0], b.inputs["Normal"])
    # Krümel dreiseitig in Weltmaßen und Tönung der Schicht an verzogenen Stellen, wie ERDWAND_HLSL (hier überall nah)
    L, X = nt.links.new, nt.nodes.new
    ort, sep = X("ShaderNodeNewGeometry"), X("ShaderNodeSeparateXYZ")
    L(ort.outputs["Normal"], sep.inputs[0])
    def rechne(op, a, b_):
        q = X("ShaderNodeMath"); q.operation = op
        for i_, v in enumerate((a, b_)):
            if isinstance(v, (int, float)): q.inputs[i_].default_value = v
            else: L(v, q.inputs[i_])
        return q.outputs[0]
    zug = X("ShaderNodeMapRange"); zug.interpolation_type = "SMOOTHSTEP"
    zu_, zs_ = X("ShaderNodeAttribute"), X("ShaderNodeSeparateXYZ")
    zu_.attribute_name = "fein"; L(zu_.outputs["Vector"], zs_.inputs[0]); L(zs_.outputs[2], zug.inputs[0])
    zug.interpolation_type = "LINEAR"
    def krume(datei, cm):
        t, k = X("ShaderNodeTexImage"), X("ShaderNodeVectorMath")
        t.image = bpy.data.images.load(os.path.join(HERE, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Texturen", datei)); t.projection, t.projection_blend = "BOX", 0.3
        k.operation = "SCALE"; k.inputs["Scale"].default_value = 1.0 / cm
        L(ort.outputs["Position"], k.inputs[0]); L(k.outputs[0], t.inputs[0])
        bw = X("ShaderNodeRGBToBW"); L(t.outputs[0], bw.inputs[0])
        return rechne("DIVIDE", bw.outputs[0], 0.245)
    grob, fein = krume("SandDetail_Albedo.jpg", 5.0), krume("ErdeFein_Albedo.jpg", 1.144)
    stark = rechne("MAXIMUM", zug.outputs[0], 0.75)
    k = rechne("MULTIPLY", rechne("ADD", rechne("MULTIPLY", rechne("SUBTRACT", grob, 1.0), stark), 1.0), rechne("ADD", rechne("MULTIPLY", rechne("SUBTRACT", fein, 1.0), 0.7), 1.0))
    weich = bild("Farbe", True); weich.image = weich.image.copy(); weich.image.scale(96, 72)
    mi, sk = X("ShaderNodeMix"), X("ShaderNodeVectorMath")
    mi.data_type = "RGBA"; sk.operation = "SCALE"
    L(rechne("MULTIPLY", zug.outputs[0], 0.92), mi.inputs[0]); L(b.inputs["Base Color"].links[0].from_socket, mi.inputs[6]); L(weich.outputs[0], mi.inputs[7])
    L(mi.outputs[2], sk.inputs[0]); L(k, sk.inputs["Scale"]); L(sk.outputs[0], b.inputs["Base Color"])
    bu = X("ShaderNodeBump"); bu.inputs[0].default_value, bu.inputs[1].default_value = 1.0, 0.06
    L(k, bu.inputs["Height"]); L(nm.outputs[0], bu.inputs["Normal"]); L(bu.outputs[0], b.inputs["Normal"])
    b.inputs["Roughness"].default_value = 0.92
    b.inputs["Specular IOR Level"].default_value = 0.25
    return m
WAND = wandstoff()
_wand = _json.load(open(os.path.join(SZENE, "wand.json")))
for _k in "01":
    teile_stellen(_wand["%d%s" % (globals().get("WANDSEITE", 3), _k)])
for teil_ in ("wand%d0" % globals().get("WANDSEITE", 3), "wand%d1" % globals().get("WANDSEITE", 3)):
    wp_, wu_, wn_, wi_ = (np.fromfile(os.path.join(SZENE, "%s_%s.bin" % (teil_, k)), t).reshape(-1, c) for k, t, c in (("p", np.float32, 3), ("u", np.float32, 2), ("n", np.float32, 3), ("i", np.int32, 3)))
    me = bpy.data.meshes.new(teil_)
    me.from_pydata(wp_[:, [0, 2, 1]].tolist(), [], wi_[:, ::-1].tolist())
    lage_ = me.uv_layers.new(name="UVMap")
    ecken_ = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", ecken_)
    lage_.data.foreach_set("uv", (wu_[ecken_] * [1, -1]).astype(np.float32).ravel())
    me.attributes.new("hang", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.fromfile(os.path.join(SZENE, "%s_h.bin" % teil_), np.float32))
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.normals_split_custom_set_from_vertices(wn_[:, [0, 2, 1]].tolist())
    me.materials.append(WAND)
    sc.collection.objects.link(bpy.data.objects.new(teil_, me))
# Erdsockel unter dem Becken in der Flucht der Erde (AAntTerrarium, "Erdsockel")
so_, x_, z_, o_ = bpy.data.meshes.new("sockel"), S["size"][0] / 2, S["size"][2] / 2, S["origin"]
mx_, mz_ = o_[0] + x_, o_[2] + z_
so_.from_pydata([(mx_ + a * x_, mz_ + c * z_, o_[1] - t) for t in (0, 27) for a, c in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [], [(0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)])
so_.attributes.new("wet", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", [0.45, 0, 0] * 8)
so_.materials.append(sandstoff)
sc.collection.objects.link(bpy.data.objects.new("sockel", so_))
boden_ = bpy.data.meshes.new("waldboden")
zb = S["origin"][1] - 26.45  # wie im Spiel seit VERSION 86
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
for a, b in ((tc.outputs["Generated"], mp.inputs[0]), (mp.outputs[0], en.inputs[0])):
    wd.node_tree.links.new(a, b)
# Tönung wie im Spiel (M_Natur und Himmelslicht): das Foto allein ist fast weiß und macht Schatten und Steine bläulich
ton_, mal_, weg_ = (wd.node_tree.nodes.new("ShaderNode" + n) for n in ("Mix", "Mix", "LightPath"))
ton_.data_type = mal_.data_type = "RGBA"
mal_.blend_type = "MULTIPLY"
farb_ = lambda n: [x for x in n.inputs if x.type == "RGBA"]
faktor_ = lambda n: next(x for x in n.inputs if x.enabled and x.type == "VALUE")
aus_ = lambda n: next(x for x in n.outputs if x.type == "RGBA")
farb_(ton_)[0].default_value, farb_(ton_)[1].default_value = (1.0, 0.89, 0.70, 1), (1.20, 1.05, 0.72, 1)
faktor_(mal_).default_value = 1.0
for a, b in ((weg_.outputs["Is Camera Ray"], faktor_(ton_)), (en.outputs[0], farb_(mal_)[0]), (aus_(ton_), farb_(mal_)[1]), (aus_(mal_), hg.inputs[0])):
    wd.node_tree.links.new(a, b)
hg.inputs[1].default_value = 1.0
light("SUN", Vector((10.1, -22.6, 31.4)), Vector((0, 0, 0)), 6.0, (1.0, 0.86, 0.66), angle=math.radians(1.5))      # Nachmittagssonne von vorn rechts, wie im Spiel seit VERSION 86
