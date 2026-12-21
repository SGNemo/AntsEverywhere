# -*- coding: utf-8 -*-
"""
Materialien der Lebewesen (Thread "Ameisen in Unreal darstellen"). Wird von ae_aufbau.py aufgerufen: build(h).

  M_AmeisePanzer  Ameisen (Arbeiterin, Königin, Jungtiere, ferne Formen): schwarzbraun, matt-seidig mit leichtem
                  Glanz (Klarlack), Beine/Fühler/Mandibeln etwas heller rötlich, Facettenaugen glänzend schwarz,
                  Borsten hell goldbraun, frisch geschlüpfte Tiere hell graubraun, voller Kropf zeigt die hellen
                  Gelenkhäute zwischen den Hinterleibsplatten.
  M_AmeiseBrut    Eier (glänzend weißlich), Larven (weiß, Darm schimmert durch, wenn sie gefüttert sind),
                  Kokons (beige-braun, matt, schwarzer Kotfleck an einem Ende) – durchscheinend (Subsurface).
  M_AmeiseHonig   Honigtropfen: bernsteinfarben, glasklar glänzend, durchscheinend.

Eingänge aus C++ (UAntCreaturesComponent, Formen aus AntMeshKit):
  Ecken-Farbe   R = Gelenkhaut / Darm / Kotfleck, G = Auge, B = Borste, A = Beine/Fühler/Mandibeln (Brut: Kopfkapsel)
  Instanz-Daten (PerInstanceCustomData)
     Ameisen  0 = Jungtier 0..1, 1 = Kropf 0..1, 2 = Zufall 0..1, 3 = Königin
     Brut     0 = Futter der Larve 0..1, 1 = Alter im Stadium, 2 = Zufall, 3 = Stadium (1 Ei, 2 Larve, 3 Puppe)
Die gleiche Rechnung steht als Nachbau in Tools/AntVisLab/web/page.html (Vorschaubilder ohne Unreal).
"""
import unreal

MEL = unreal.MaterialEditingLibrary

CUTICLE_HLSL = r"""
// Lasius niger: schwarzbraun; Beine, Fühler, Mandibeln etwas heller und rötlicher
float3 body = float3(0.0105, 0.0085, 0.0068);
float3 limb = float3(0.030, 0.019, 0.011);
float3 c = lerp(body, limb, VA);
c *= 0.85 + 0.3 * D2;                                     // kleine Unterschiede zwischen den Tieren
float3 callow = lerp(float3(0.30, 0.20, 0.12), float3(0.42, 0.30, 0.18), VA);
c = lerp(c, callow, smoothstep(0.0, 1.0, D0));            // frisch geschlüpft: hell graubraun, dunkelt nach
c = lerp(c, float3(0.16, 0.14, 0.11), VR * smoothstep(0.45, 1.0, D1)); // gedehnte Gelenkhaut bei vollem Kropf
c = lerp(c, float3(0.006, 0.006, 0.006), VG);             // Facettenaugen
c = lerp(c, float3(0.22, 0.17, 0.11), VB);                // Borsten
// feine anliegende Behaarung (Pubeszenz): seidiger, heller Schimmer bei streifendem Blick
c += float3(0.05, 0.042, 0.032) * Fr * (1.0 - VG) * (1.0 - VB) * (1.0 - 0.6 * VA);
Rough = lerp(lerp(lerp(0.5, 0.2, VG), 0.32, VR * D1), 0.65, VB);
// Röntgen-Ansicht (Erde ausgeblendet): hellgrau, Jungtiere gelblich, kaum selbstleuchtend
if (X > 0.5)
{
    c = lerp(float3(0.30, 0.30, 0.33), float3(0.22, 0.19, 0.10), smoothstep(0.0, 1.0, D0)); // gedämpft (Nutzer: zu hell)
    c = lerp(c, float3(0.08, 0.08, 0.09), VG);
    Rough = 0.4;
}
Glow = c * 0.05 * X;
return c;
"""

BROOD_HLSL = r"""
float3 egg = float3(0.72, 0.70, 0.60);
float3 larva = lerp(float3(0.66, 0.63, 0.54), float3(0.42, 0.33, 0.18), VR * D0 * 0.8); // Darm schimmert durch
larva = lerp(larva, float3(0.62, 0.55, 0.42), VA);                                     // Kopfkapsel
float3 cocoon = lerp(float3(0.55, 0.42, 0.26), float3(0.62, 0.50, 0.33), D2);
cocoon = lerp(cocoon, float3(0.05, 0.035, 0.025), VR);                                 // Kotfleck (Mekonium)
Rough = D3 < 1.5 ? 0.3 : (D3 < 2.5 ? 0.45 : 0.85);
Sss = D3 < 2.5 ? 0.7 : 0.25;
float3 col = D3 < 1.5 ? egg : (D3 < 2.5 ? larva : cocoon);
// Röntgen-Ansicht: Brut rosa, leicht selbstleuchtend
if (X > 0.5) { col = float3(0.45, 0.06, 0.14); Rough = 0.4; Sss = 0.1; }
Glow = col * 0.05 * X;
return col;
"""


def _custom_input(name):
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", name)
    return ci


def _custom_output(name, typ):
    co = unreal.CustomOutput()
    co.set_editor_property("output_name", name)
    co.set_editor_property("output_type", typ)
    return co


def _inputs(h, m, cu, x0, with_fresnel):
    """Ecken-Farbe (VR, VG, VB, VA) und Instanz-Daten (D0..D3) an den Custom-Knoten anschließen."""
    vc = h["expr"](m, unreal.MaterialExpressionVertexColor, x0, -300)
    for ch in ("R", "G", "B", "A"):
        if not MEL.connect_material_expressions(vc, ch, cu, "V" + ch):
            h["warn"]("Ameisen-Material: Ecken-Farbe %s nicht verbunden" % ch)
    for i in range(4):
        d = h["expr"](m, unreal.MaterialExpressionPerInstanceCustomData, x0, -100 + 110 * i)
        h["setp"](d, "data_index", i)
        h["setp"](d, "default_value", 0.0)
        if not MEL.connect_material_expressions(d, "", cu, "D%d" % i):
            h["warn"]("Ameisen-Material: Instanz-Daten %d nicht verbunden" % i)
    if with_fresnel:
        fr = h["expr"](m, unreal.MaterialExpressionFresnel, x0, 350)
        h["setp"](fr, "exponent", 3.0)
        h["setp"](fr, "base_reflect_fraction", 0.0)
        MEL.connect_material_expressions(fr, "", cu, "Fr")


def _xray(h, m, cu):
    """Parameter "Roentgen" (0/1, setzt UAntCreaturesComponent) an X, Ausgang Glow an Emissive."""
    x = h["scalar_param"](m, "Roentgen", 0.0, -800, 470)
    if not MEL.connect_material_expressions(x, "", cu, "X"):
        h["warn"]("Ameisen-Material: Roentgen-Parameter nicht verbunden")
    MEL.connect_material_property(cu, "Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def cuticle_material(h):
    m = h["new_material"]("M_AmeisePanzer")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 0)
    cu.set_editor_property("code", CUTICLE_HLSL)
    cu.set_editor_property("description", "Ameisen-Panzer (Lasius niger)")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "Fr", "X"]])
    cu.set_editor_property("additional_outputs", [_custom_output("Rough", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _inputs(h, m, cu, -800, True)
    _xray(h, m, cu)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.5, -350, 250), "", unreal.MaterialProperty.MP_SPECULAR)
    # Klarlack: dünne, leicht glänzende Wachsschicht über dem matten Panzer
    try:
        MEL.connect_material_property(h["const1"](m, 0.35, -350, 330), "", unreal.MaterialProperty.MP_CUSTOM_DATA0)
        MEL.connect_material_property(h["const1"](m, 0.35, -350, 410), "", unreal.MaterialProperty.MP_CUSTOM_DATA1)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Klarlack nicht gesetzt: %s" % e)
    return h["finish"](m)


def brood_material(h):
    m = h["new_material"]("M_AmeiseBrut")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 0)
    cu.set_editor_property("code", BROOD_HLSL)
    cu.set_editor_property("description", "Brut: Ei, Larve, Kokon")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "X"]])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    cu.set_editor_property("additional_outputs", [_custom_output("Rough", F1), _custom_output("Sss", F1),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _inputs(h, m, cu, -800, False)
    _xray(h, m, cu)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Sss", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(h["const1"](m, 0.5, -350, 250), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(h["const3"](m, (0.85, 0.70, 0.50), -350, 330), "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    return h["finish"](m)


def honey_material(h):
    m = h["new_material"]("M_AmeiseHonig")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    h["setp"](m, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    MEL.connect_material_property(h["const3"](m, (0.55, 0.24, 0.02), -350, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(h["const1"](m, 0.04, -350, 100), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.6, -350, 180), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(h["const1"](m, 0.7, -350, 260), "", unreal.MaterialProperty.MP_OPACITY)
    try:
        MEL.connect_material_property(h["const1"](m, 1.49, -350, 340), "", unreal.MaterialProperty.MP_REFRACTION)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Honig: Brechung nicht gesetzt: %s" % e)
    return h["finish"](m)


def build(h):
    for f in (cuticle_material, brood_material, honey_material):
        try:
            f(h)
        except Exception as e:  # noqa: BLE001  (ein fehlendes Material soll die anderen nicht verhindern)
            h["warn"]("%s fehlgeschlagen: %s" % (f.__name__, e))
    h["log"]("Ameisen-Materialien: M_AmeisePanzer, M_AmeiseBrut, M_AmeiseHonig")
