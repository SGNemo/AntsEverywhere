# -*- coding: utf-8 -*-
"""
Sommerwiese und Reagenzglas für den Spielstart (AAntIntro): importiert Rohdaten/Wiese (Poly Haven, CC0, siehe Tools/Deko/wiese.py)
nach /Game/AntsEverywhere/Deko und legt die Materialien an: Gras, Löwenzahn, Kraut, Wiesenboden, Halm, Himmel, Watte, Glas, Wasser.
Wird nach ae_deko.py von ae_aufbau.py aufgerufen; build(h) ist ein Generator wie dort und benutzt dessen Helfer.
"""
import json
import os

import unreal

import ae_deko as deko

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
SAETZE = ("gras", "loewenzahn", "kraut")
# Boden der Wiese: wie die Erdkrümel, aber größere Kachel und heller (trocken getreten); Werte aus Tools/IntroLab/bild.py
BODEN = ("T_Erde", 3.2, (0.075, 0.049, 0.031), (0.115, 0.076, 0.048), (0.15, 0.10, 0.065), 0.85)

WIND_HLSL = r"""
// Leichter Wind: Halme biegen sich mit der Höhe (P in cm, die Wiese steht auf Höhe 0)
float h = max(P.z, 0.0);
float a = 0.035 * Wind * h * saturate(h / 12.0);
float t = Zeit + Zufall * 0.8;
float s = sin(t * 1.15 + P.x * 0.030 + P.y * 0.021) + 0.45 * sin(t * 2.7 + P.x * 0.11) + 0.2 * sin(t * 6.1 + P.y * 0.35);
return float3(0.55, 0.83, -0.12 * s) * (s * a);
"""


def _wind(h, m):
    P = unreal.MaterialProperty
    wp = h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, 900)
    try:
        wp.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Wind: Weltposition ohne Versatz nicht gesetzt: %s" % e)
    cu = deko._custom(h, m, WIND_HLSL, "Wind", [
        ("P", wp, ""),
        ("Zeit", h["expr"](m, unreal.MaterialExpressionTime, -900, 1000), ""),
        ("Zufall", deko._random(h, m), ""),
        ("Wind", h["scalar_param"](m, "Wind", 1.0, -900, 1100), ""),
    ], [], -500, 950)
    MEL.connect_material_property(cu, "", P.MP_WORLD_POSITION_OFFSET)


def himmel_material(h, tex):
    """Rundum-Foto auf der Innenseite einer Kugel. Das Bild ist gestaucht gespeichert (x -> 2x / (1 + 2x)), hier zurückgerechnet."""
    P = unreal.MaterialProperty
    m = h["new_material"]("M_Himmel")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    h["setp"](m, "is_sky", True)
    ts = h["expr"](m, unreal.MaterialExpressionTextureSample, -700, 0)
    ts.set_editor_property("texture", tex)
    ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    cu = deko._custom(h, m, "float3 t = min(Bild.rgb, 0.985);\nreturn t / (2.0 * (1.0 - t)) * Helligkeit;", "Himmel entstauchen", [
        ("Bild", ts, "RGB"),
        ("Helligkeit", h["scalar_param"](m, "Brightness", 2.2, -700, 300), ""),
    ], [])
    MEL.connect_material_property(cu, "", P.MP_EMISSIVE_COLOR)
    return h["finish"](m)


def glas_material(h, name, color, rand, mitte, rough):
    """Klares Glas oder Wasser: in der Mitte fast unsichtbar, am Rand sichtbar (Fresnel), mit Glanzlichtern."""
    P = unreal.MaterialProperty
    m = h["new_material"](name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    h["setp"](m, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    fr = h["expr"](m, unreal.MaterialExpressionFresnel, -700, 100)
    h["setp"](fr, "exponent", 3.0)
    h["setp"](fr, "base_reflect_fraction", 0.0)
    mul = h["expr"](m, unreal.MaterialExpressionMultiply, -500, 100)
    mul.set_editor_property("const_b", rand)
    MEL.connect_material_expressions(fr, "", mul, "A")
    add = h["expr"](m, unreal.MaterialExpressionAdd, -350, 100)
    add.set_editor_property("const_b", mitte)
    MEL.connect_material_expressions(mul, "", add, "A")
    MEL.connect_material_property(h["const3"](m, color, -400, 0), "", P.MP_BASE_COLOR)
    MEL.connect_material_property(add, "", P.MP_OPACITY)
    MEL.connect_material_property(h["const1"](m, rough, -400, 250), "", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.5, -400, 350), "", P.MP_SPECULAR)
    return h["finish"](m)


def build(h):
    base = os.path.dirname(h["raw_dir"])
    raw = os.path.join(base, "Wiese")
    if not os.path.isdir(raw):
        h["warn"]("Ordner fehlt: %s – der Hochzeitsflug läuft ohne Pflanzen" % raw)
        return
    with open(os.path.join(raw, "wiese.json"), "r", encoding="utf-8") as f:
        info = json.load(f)

    # Einfache Materialien: Halm, Watte, Glas, Wasser
    h["simple_material"]("M_Wiesenhalm", (0.16, 0.24, 0.05), 0.5, 0.4, subsurface=(0.35, 0.5, 0.12), instanced=False)
    h["simple_material"]("M_Watte", (0.86, 0.86, 0.84), 0.95, 0.15, subsurface=(0.85, 0.85, 0.82), instanced=False)
    h["simple_material"]("M_Watte_nass", (0.60, 0.62, 0.60), 0.45, 0.4, subsurface=(0.6, 0.62, 0.6), instanced=False)
    glas_material(h, "M_Reagenzglas", (0.70, 0.78, 0.78), 0.5, 0.03, 0.04)
    glas_material(h, "M_Glaswasser", (0.55, 0.70, 0.74), 0.3, 0.10, 0.02)
    yield 5

    try:
        sky = h["import_texture"](os.path.join(raw, "T_Wiese_Himmel.jpg"), "T_Wiese_Himmel", "color")
        h["setp"](sky, "never_stream", True)
        himmel_material(h, sky)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Himmel der Wiese fehlgeschlagen: %s" % e)
    yield 5

    # Boden: Fotos hat ae_deko.py schon importiert
    try:
        tex = {}
        for part in ("farbe", "normal", "maske"):
            tex[part] = unreal.load_asset("%s/%s_%s" % (h["TEX"], BODEN[0], part))
            if tex[part] is None:
                raise RuntimeError("Textur %s_%s fehlt" % (BODEN[0], part))
        deko.STEIN["wiesenboden"] = BODEN
        deko.stein_material(h, "wiesenboden", tex)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Wiesenboden fehlgeschlagen: %s" % e)
    finally:
        deko.STEIN.pop("wiesenboden", None)
    yield 5

    # Blätter: Material wie die Terrarium-Deko, aber mit Wind statt "an die Scheibe gedrückt"
    mats = {}
    leaf, pressed = deko.LEAF, deko._pressed_to_glass
    try:
        deko.LEAF, deko._pressed_to_glass = leaf + SAETZE, _wind
        for key in SAETZE:
            try:
                tex = {}
                for part, kind in (("farbe", "color"), ("normal", "normal"), ("maske", "linear")):
                    n = "T_Deko_%s_%s" % (key, part)
                    tex[part] = h["import_texture"](os.path.join(raw, n + ".jpg"), n, kind)
                mats[key] = deko.deko_material(h, key, tex)
            except Exception as e:  # noqa: BLE001
                h["warn"]("Wiesen-Material %s fehlgeschlagen: %s" % (key, e))
            yield 3
    finally:
        deko.LEAF, deko._pressed_to_glass = leaf, pressed

    done = 0
    for name in sorted(info):
        try:
            mesh = deko.import_mesh(h, os.path.join(raw, name + ".glb"), name)
            if info[name]["textur"] in mats:
                mesh.set_material(0, mats[info[name]["textur"]])
            deko._check_size(h, name, mesh, info[name])
            done += 1
        except Exception as e:  # noqa: BLE001
            h["warn"]("Wiese %s fehlgeschlagen: %s" % (name, e))
        yield 2
    if EAL.does_directory_exist(deko.IMPORT):
        EAL.delete_directory(deko.IMPORT)
    h["log"]("Wiese: %d von %d Formen importiert" % (done, len(info)))
    yield 5
