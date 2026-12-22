# -*- coding: utf-8 -*-
"""
Natürliche Deko: importiert Rohdaten/Deko (Foto-Scans, CC0, siehe Tools/Deko) nach /Game/AntsEverywhere/Deko und
legt die Materialien M_Deko_<Satz> an. Wird von ae_aufbau.py aufgerufen: build(h) ist ein Generator (Frames zwischen
den Schritten), h enthält die Hilfsfunktionen von dort. Aufgestellt wird alles von UAntDekoComponent (C++).

Je Form stehen Textursatz und Maße in deko.json. Weicht das importierte Maß ab, steht eine Warnung im Output Log;
Achsen und Einheit gleicht das Spiel über SM_Marker selbst aus.
"""
import json
import os

import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
DEKO = "/Game/AntsEverywhere/Deko"
IMPORT = DEKO + "/_Import"

# Farbe je Stück: zwischen beiden Werten nach Zufallszahl der Instanz (wie Tools/Deko/bild.py)
TINT = {
    "steine": ((0.66, 0.80, 0.88), (1.05, 1.22, 1.30)),
    "felsen": ((0.62, 0.70, 0.76), (1.05, 1.12, 1.18)),
    "rinde": ((0.45, 0.38, 0.32), (0.85, 0.72, 0.60)),
    "zweig": ((0.60, 0.52, 0.45), (0.90, 0.80, 0.70)),
    "moos": ((0.62, 1.05, 0.55), (1.45, 1.75, 0.80)),
}
LEAF = ("moos", "calathea", "farn", "klee", "blattpflanze", "trieb")
SETS = ("steine", "felsen", "rinde", "zweig") + LEAF

KRUME_HLSL = r"""
// Erdkrümel: gleiche Fotostruktur und Farbe wie die dunkle Oberfläche in M_Sand, je Stück etwas heller oder dunkler
#if RAYHITGROUPSHADER || COMPUTESHADER
#define BTS(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, 0)
#else
#define BTS(T, uv) Texture2DSample(T, T##Sampler, uv)
#endif
float3 w = pow(abs(normalize(N)), 4.0); w /= max(w.x + w.y + w.z, 1e-5);
float3 q = P / 1.1 + Zufall * 7.0;
float3 d = BTS(DetA, q.yz).rgb * w.x + BTS(DetA, q.xz).rgb * w.y + BTS(DetA, q.xy).rgb * w.z;
float lum = pow(dot(d, float3(0.3, 0.5, 0.2)) / 0.255, 1.25);
#undef BTS
return lerp(float3(0.055, 0.034, 0.021), float3(0.120, 0.075, 0.045), Zufall) * lum;
"""


def _connect(h, a, out, b, inp):
    if not MEL.connect_material_expressions(a, out, b, inp):
        h["warn"]("Deko-Material: %s nicht verbunden" % inp)


def _random(h, m):
    d = h["expr"](m, unreal.MaterialExpressionPerInstanceCustomData, -1100, 300)
    h["setp"](d, "data_index", 0)
    h["setp"](d, "const_default_value", 0.5)  # Einzelstücke (Schalen, Teller) haben keine Instanz-Daten
    return d


def _mul(h, m, a, b, x, y):
    e = h["expr"](m, unreal.MaterialExpressionMultiply, x, y)
    _connect(h, a[0], a[1], e, "A")
    _connect(h, b[0], b[1], e, "B")
    return (e, "")


def _sample(h, m, tex, sampler, y):
    e = h["expr"](m, unreal.MaterialExpressionTextureSample, -1100, y)
    e.set_editor_property("texture", tex)
    e.set_editor_property("sampler_type", sampler)
    return e


def deko_material(h, key, tex):
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    leaf = key in LEAF
    m = h["new_material"]("M_Deko_" + key)
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    if leaf:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        h["setp"](m, "opacity_mask_clip_value", 0.4)
    col = _sample(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, -300)
    nor = _sample(h, m, tex["normal"], S.SAMPLERTYPE_NORMAL, 0)
    mask = _sample(h, m, tex["maske"], S.SAMPLERTYPE_MASKS, 600)
    base = (col, "RGB")
    if key in TINT:
        lerp = h["expr"](m, unreal.MaterialExpressionLinearInterpolate, -800, 200)
        _connect(h, h["const3"](m, TINT[key][0], -1100, 150), "", lerp, "A")
        _connect(h, h["const3"](m, TINT[key][1], -1100, 220), "", lerp, "B")
        _connect(h, _random(h, m), "", lerp, "Alpha")
        base = _mul(h, m, base, (lerp, ""), -600, -200)
    if key == "moos":  # Eckenfarbe: Büschel unten dunkel
        vc = h["expr"](m, unreal.MaterialExpressionVertexColor, -800, -400)
        base = _mul(h, m, base, (vc, "R"), -450, -200)
    MEL.connect_material_property(base[0], base[1], P.MP_BASE_COLOR)
    MEL.connect_material_property(nor, "RGB", P.MP_NORMAL)
    MEL.connect_material_property(mask, "R", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(mask, "G", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.35, -400, 400), "", P.MP_SPECULAR)
    if leaf:
        MEL.connect_material_property(mask, "B", P.MP_OPACITY_MASK)
        # Gegenlicht scheint gelbgrün durchs Blatt
        thru = _mul(h, m, base, (h["const3"](m, (0.45, 0.55, 0.2), -600, 700), ""), -400, 650)
        MEL.connect_material_property(thru[0], thru[1], P.MP_SUBSURFACE_COLOR)
    return h["finish"](m)


def krume_material(h, sand):
    m = h["new_material"]("M_Deko_krume")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -400, 0)
    cu.set_editor_property("code", KRUME_HLSL)
    cu.set_editor_property("description", "Erdkrümel")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    names = ["P", "N", "Zufall", "DetA"]
    inputs = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    cu.set_editor_property("inputs", inputs)
    t = h["expr"](m, unreal.MaterialExpressionTextureObjectParameter, -800, 200)
    t.set_editor_property("parameter_name", "Koerner_Farbe")
    t.set_editor_property("texture", sand)
    t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    src = (h["expr"](m, unreal.MaterialExpressionWorldPosition, -800, -200),
           h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -800, -100), _random(h, m), t)
    for a, n in zip(src, names):
        _connect(h, a, "", cu, n)
    P = unreal.MaterialProperty
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(h["const1"](m, 0.95, -400, 300), "", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.3, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


def import_mesh(h, path, name):
    """glTF legt je nach Unreal-Version Unterordner und Platzhalter-Materialien an: im Zwischenordner importieren
    und nur die Form nach DEKO holen."""
    tmp = IMPORT + "/" + name
    objs = h["import_file"](path, tmp)
    mesh = next((o for o in objs if isinstance(o, unreal.StaticMesh)), None)
    if mesh is None:
        for p in EAL.list_assets(tmp, recursive=True, include_folder=False):
            o = unreal.load_asset(p)
            if isinstance(o, unreal.StaticMesh):
                mesh = o
                break
    if mesh is None:
        raise RuntimeError("keine Form in " + path)
    target = DEKO + "/" + name
    if EAL.does_asset_exist(target):
        EAL.delete_asset(target)
    if not EAL.rename_loaded_asset(mesh, target):
        raise RuntimeError("%s nicht nach %s verschoben" % (name, target))
    return unreal.load_asset(target)


def _check_size(h, name, mesh, info):
    b = mesh.get_bounding_box()
    got = sorted((b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z))
    want = sorted(hi - lo for lo, hi in zip(info["min"], info["max"]))
    if any(abs(g - w) > 0.05 * w + 0.02 for g, w in zip(got, want)):
        h["warn"]("Deko %s: Maß %s statt %s cm" % (name, [round(v, 3) for v in got], [round(v, 3) for v in want]))


def _nanite(h, mesh):
    try:
        s = mesh.get_editor_property("nanite_settings")
        s.set_editor_property("enabled", True)
        unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, s, True)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Nanite für %s nicht gesetzt: %s" % (mesh.get_name(), e))


def build(h):
    raw = os.path.join(os.path.dirname(h["raw_dir"]), "Deko")
    if not os.path.isdir(raw):
        h["warn"]("Ordner fehlt: %s – Terrarium bleibt ohne Deko" % raw)
        return
    with open(os.path.join(raw, "deko.json"), "r", encoding="utf-8") as f:
        info = json.load(f)
    if not EAL.does_directory_exist(DEKO):
        EAL.make_directory(DEKO)
    mats = {}
    for key in SETS:
        try:
            tex = {}
            for part, kind in (("farbe", "color"), ("normal", "normal"), ("maske", "linear")):
                n = "T_Deko_%s_%s" % (key, part)
                tex[part] = h["import_texture"](os.path.join(raw, n + ".jpg"), n, kind)
            mats[key] = deko_material(h, key, tex)
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko-Material %s fehlgeschlagen: %s" % (key, e))
        yield 3
    mats["krume"] = krume_material(h, h["sand_texture"])
    yield 5
    done = 0
    for name in sorted(info):
        try:
            mesh = import_mesh(h, os.path.join(raw, name + ".glb"), name)
            key = info[name]["textur"]
            if key in mats:
                mesh.set_material(0, mats[key])
            if key and key not in LEAF:
                _nanite(h, mesh)
            _check_size(h, name, mesh, info[name])
            done += 1
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko %s fehlgeschlagen: %s" % (name, e))
        yield 2
    if EAL.does_directory_exist(IMPORT):
        EAL.delete_directory(IMPORT)
    h["log"]("Deko: %d von %d Formen importiert" % (done, len(info)))
    yield 10
