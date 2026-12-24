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


# Glas, Wasser, Schatten des Reagenzglases. Vormultipliziert (Alpha Composite): Glow kommt ungeschwächt dazu, so bleiben Spiegelungen
# auch auf fast durchsichtigem Glas sichtbar. N = Normale, V = Richtung zur Kamera, Glanz = Helligkeit der Spiegelungen.
# Tools/IntroLab/bild.py liest dieselben Texte für die Vorschau (OSL): nur Skalare, float3, .x/.y/.z und die Funktionen hier benutzen.
GLAS_HLSL = r"""
float nv = saturate(dot(N, V));
// quer zur Achse gemessen: sonst wird das Glas milchig oder grün, sobald man schräg an ihm entlang schaut (Ende des Films)
float3 Vq = V - A * dot(V, A);
float f = 1.0 - saturate(dot(N, Vq) / max(length(Vq), 0.05));
float3 R = 2.0 * nv * N - V;
// zum Rand hin dunkelgrün (dort schaut man lange durch die Wand), davor ein heller Saum
float rand = smoothstep(0.30, 0.66, f);
float saum = smoothstep(0.10, 0.20, f) * (1.0 - smoothstep(0.24, 0.36, f));
// Spiegelung eines Fensters mit Sprosse vorne oben und ein schmaler Streifen von hinten
float vorn = 1.0 - smoothstep(-0.1, 0.1, R.x);
float quer = abs(R.y);
float fenster = smoothstep(0.62, 0.72, R.z) * (1.0 - smoothstep(0.78, 0.88, R.z)) * vorn * (1.0 - smoothstep(0.30, 0.44, quer)) * smoothstep(0.004, 0.035, quer);
float hinten = smoothstep(0.74, 0.79, R.z) * (1.0 - smoothstep(0.86, 0.90, R.z)) * (1.0 - vorn);
float raum = f * f * saturate(0.5 + 0.5 * R.z);
float kante = smoothstep(0.55, 0.9, abs(dot(N, A)));   // rund geschmolzener Rand der Öffnung: hell
Opac = saturate(0.05 + 0.80 * rand + 0.03 * saum + 0.12 * fenster) * (1.0 - 0.6 * kante);
Glow = (float3(1.00, 0.96, 0.90) * (0.62 * fenster + 0.35 * hinten) + float3(0.80, 0.90, 0.92) * (0.03 * saum + 0.05 * raum * (1.0 - rand) + 0.05 * kante)) * Glanz;
return lerp(float3(0.22, 0.30, 0.28), float3(0.004, 0.034, 0.023), saturate(4.0 * rand)) * Opac;
"""

WASSER_HLSL = r"""
float nv = saturate(dot(N, V));
// quer zur Achse gemessen: sonst wird das Glas milchig oder grün, sobald man schräg an ihm entlang schaut (Ende des Films)
float3 Vq = V - A * dot(V, A);
float f = 1.0 - saturate(dot(N, Vq) / max(length(Vq), 0.05));
float rand = smoothstep(0.30, 0.85, f);
// Wasser im Glas ist eine Linse: unten sammelt es das Licht zu einem hellen Band, am Rand wird es dunkel
float band = smoothstep(-0.62, -0.42, N.z) * (1.0 - smoothstep(-0.36, -0.14, N.z));
Opac = saturate(0.50 + 0.36 * rand);
Glow = float3(0.70, 0.92, 1.00) * (0.42 * band * (1.0 - rand) + 0.05) * Glanz;
return lerp(float3(0.045, 0.22, 0.28), float3(0.005, 0.04, 0.055), saturate(1.6 * rand)) * Opac;
"""

SCHATTEN_HLSL = r"""
// Schatten und Lichtlinie unter dem Glas: Q = quer (cm, nach hinten), L = längs (cm ab dem geschlossenen Ende)
float ende = smoothstep(-0.1, 0.7, L) * (1.0 - smoothstep(13.6, 14.4, L));
float wasser = 1.0 - smoothstep(4.3, 4.9, L);
float halb = 1.0 - smoothstep(0.35, 1.05, abs(Q - 0.45));
float kante = exp(-Q * Q / 0.05);
float licht = exp(-(Q - 0.62) * (Q - 0.62) / (0.012 + 0.012 * wasser));
Opac = saturate((halb * (0.30 + 0.18 * wasser) + 0.45 * kante) * (1.0 - 0.7 * licht)) * ende;
Glow = float3(1.00, 0.72, 0.42) * licht * (0.16 + 0.34 * wasser) * ende * Glanz;
return float3(0.0, 0.0, 0.0);
"""


def _achse(m, h):
    """Achse des Glases im Raum (Parameter "Achse", setzt AAntIntro); nur RGB weitergeben."""
    v = h["expr"](m, unreal.MaterialExpressionVectorParameter, -1100, 600)
    v.set_editor_property("parameter_name", "Achse")
    v.set_editor_property("default_value", unreal.LinearColor(0.0, 1.0, 0.0, 0.0))
    ma = h["expr"](m, unreal.MaterialExpressionComponentMask, -900, 600)
    for ch in ("r", "g", "b", "a"):
        ma.set_editor_property(ch, ch != "a")
    MEL.connect_material_expressions(v, "", ma, "")
    return ma


def glas_material(h, name, code, flach=False):
    """Alles unbeleuchtet: Unreals eigene Spiegelung hellt den streifend gesehenen Rand auf, dann bleibt er nicht dunkelgrün (Runde 10).
    Licht = Leuchtdichte einer weißen Fläche am Ort des Glases, damit färbt der Farbwert wie ein beleuchteter Stoff."""
    P = unreal.MaterialProperty
    m = h["new_material"](name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    glanz = ("Glanz", h["scalar_param"](m, "Glanz", 1.0, -900, 400), "")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    if not flach:
        code = code.replace("return ", "Glow += Licht * ")  # Farbe als Leuchten
        code += "return Glow;\n"
        ins = [("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, 0), ""),
               ("V", h["expr"](m, unreal.MaterialExpressionCameraVectorWS, -900, 150), ""), glanz,
               ("Licht", h["scalar_param"](m, "Licht", 2.5, -900, 500), ""), ("A", _achse(m, h), "")]
    else:
        m.set_editor_property("two_sided", True)
        uv = h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -1100, 0)
        ins = []
        for n, r in (("Q", True), ("L", False)):
            ma = h["expr"](m, unreal.MaterialExpressionComponentMask, -900, 0 if r else 150)
            for ch in ("r", "g", "b", "a"):
                ma.set_editor_property(ch, ch == ("r" if r else "g"))
            MEL.connect_material_expressions(uv, "", ma, "")
            ins.append((n, ma, ""))
        ins.append(glanz)
    cu = deko._custom(h, m, code, name, ins, [("Opac", 1), ("Glow", 3)])
    MEL.connect_material_property(cu, "Opac", P.MP_OPACITY)
    MEL.connect_material_property(cu, "Glow", P.MP_EMISSIVE_COLOR)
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
    glas_material(h, "M_Reagenzglas", GLAS_HLSL)
    glas_material(h, "M_Glaswasser", WASSER_HLSL)
    glas_material(h, "M_Glasschatten", SCHATTEN_HLSL, flach=True)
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
                    datei = os.path.join(raw, "T_Deko_%s_%s.jpg" % (key, part))
                    tex[part] = h["import_texture"](datei, "T_Wiese_%s_%s" % (key, part), kind)   # im Terrarium gibt es gleichnamige
                mats[key] = deko.deko_material(h, key, tex, "M_Wiese_" + key)
            except Exception as e:  # noqa: BLE001
                h["warn"]("Wiesen-Material %s fehlgeschlagen: %s" % (key, e))
            yield 3
    finally:
        deko.LEAF, deko._pressed_to_glass = leaf, pressed

    done = 0
    for name in sorted(info):
        try:
            # Löwenzahn und Scharbockskraut gibt es auch im Terrarium (andere Form): eigener Name, siehe AntIntro.cpp
            doppelt = os.path.exists(os.path.join(os.path.dirname(raw), "Deko", name + ".glb"))
            mesh = deko.import_mesh(h, os.path.join(raw, name + ".glb"), name.replace("SM_", "SM_Wiese_", 1) if doppelt else name)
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
