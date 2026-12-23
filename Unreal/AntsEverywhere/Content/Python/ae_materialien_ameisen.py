# -*- coding: utf-8 -*-
"""
Materialien der Lebewesen (Thread "Ameisen in Unreal darstellen"). Wird von ae_aufbau.py aufgerufen: build(h).

  M_AmeisePanzer  Ameisen (Arbeiterin, Königin, Jungtiere, ferne Formen): schwarzbraun, matt-seidig mit leichtem
                  Glanz (Klarlack), Beine/Fühler/Mandibeln etwas heller rötlich, Facettenaugen glänzend schwarz,
                  Borsten hell goldbraun, frisch geschlüpfte Tiere hell graubraun, voller Kropf zeigt die hellen
                  Gelenkhäute zwischen den Hinterleibsplatten.
  M_AmeiseBrut    Eier (glänzend weißlich), Larven (weiß, Darm schimmert durch, wenn sie gefüttert sind),
                  Kokons (beige-braun, matt, schwarzer Kotfleck an einem Ende) – durchscheinend (Subsurface).
                  Dieselbe Rechnung zeigt (Stadium 4..7) Blattläuse, Beutestücke, Kotflecken und Schimmel.
  M_AmeiseHonig   Honigtropfen: bernsteinfarben, glasklar glänzend, durchscheinend; mit Instanz-Daten 0 = 1 Wasser.
  M_AmeiseFluegel Flügel der Jungköniginnen und Männchen: durchsichtig grau, braune Adern.

Eingänge aus C++ (UAntCreaturesComponent, Formen aus AntMeshKit):
  Ecken-Farbe   R = Gelenkhaut / Darm / Kotfleck, G = Auge, B = Borste, A = Beine/Fühler/Mandibeln (Brut: Kopfkapsel)
  Instanz-Daten (PerInstanceCustomData)
     Ameisen  0 = Jungtier 0..1, 1 = Kropf 0..1, 2 = Zufall 0..1, 3 = Art (0 Arbeiterin, 1 Königin, 2 Männchen, 3 fremd)
     Brut     0 = Futter der Larve / Zerfall 0..1, 1 = Alter, 2 = Zufall,
              3 = Art (1 Ei, 2 Larve, 3 Puppe, 4 Blattlaus, 5 Beute, 6 Kot, 7 Schimmel)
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
// Art des Tieres (D3): 1 Königin, 2 Männchen (noch dunkler, matter), 3 fremde Ameise (leicht rötlich-grau)
float male = saturate(1.0 - abs(D3 - 2.0) * 4.0), foreign = saturate(1.0 - abs(D3 - 3.0) * 4.0);
c = lerp(c, c * float3(0.75, 0.75, 0.8), male);
c = lerp(c, c * float3(1.9, 1.35, 1.05), foreign * (1.0 - VG));
// feine anliegende Behaarung (Pubeszenz): seidiger, heller Schimmer bei streifendem Blick
c += float3(0.05, 0.042, 0.032) * Fr * (1.0 - VG) * (1.0 - VB) * (1.0 - 0.6 * VA);
Rough = lerp(lerp(lerp(0.5, 0.2, VG), 0.32, VR * D1), 0.65, VB);
Rough = lerp(Rough, 0.62, male * (1.0 - VG));
// Röntgen-Ansicht (Erde ausgeblendet): hellgrau, Jungtiere gelblich, kaum selbstleuchtend
if (X > 0.5)
{
    c = lerp(float3(0.30, 0.30, 0.33), float3(0.22, 0.19, 0.10), smoothstep(0.0, 1.0, D0)); // gedämpft (Nutzer: zu hell)
    c = lerp(c, float3(0.08, 0.08, 0.09), VG);
    c = lerp(c, float3(0.36, 0.16, 0.12), foreign);       // Fremde im Röntgenbild rötlich
    Rough = 0.4;
}
Glow = c * 0.05 * X;
return c;
"""

BROOD_HLSL = r"""
// D3 = Art: 1 Ei, 2 Larve, 3 Kokon, 4 Blattlaus, 5 Beutestück, 6 Kotfleck, 7 Schimmel
float3 egg = float3(0.72, 0.70, 0.60);
float3 larva = lerp(float3(0.66, 0.63, 0.54), float3(0.42, 0.33, 0.18), VR * D0 * 0.8); // Darm schimmert durch
larva = lerp(larva, float3(0.62, 0.55, 0.42), VA);                                     // Kopfkapsel
float3 cocoon = lerp(float3(0.55, 0.42, 0.26), float3(0.62, 0.50, 0.33), D2);
cocoon = lerp(cocoon, float3(0.05, 0.035, 0.025), VR);                                 // Kotfleck (Mekonium)
// Schwarze Bohnenlaus (Aphis fabae): mattschwarz, Schienen und Fühler gelbbraun, Augen rotbraun
float3 aphid = lerp(float3(0.0060, 0.0060, 0.0062), float3(0.0105, 0.0102, 0.0095), D2);
aphid = lerp(aphid, float3(0.120, 0.080, 0.036), VA);
aphid = lerp(aphid, float3(0.09, 0.02, 0.01), VG);
// Beutestück (Fruchtfliege): gelbbraune Brust, dunkle Binden, rote Augen; zerkaut/alt (D0) dunkler, grauer
float3 prey = lerp(float3(0.27, 0.145, 0.060), float3(0.030, 0.019, 0.012), VR);
prey = lerp(prey, float3(0.24, 0.018, 0.010), VG);
prey = lerp(prey, float3(0.23, 0.135, 0.060), VA);
prey = lerp(prey, float3(0.030, 0.018, 0.010), VB);           // Borsten
// Art (D1): 0 Fliege, 0,5 Mehlwurm (bernsteinfarben, glatt), 1 Grille (sandbraun, dunkel gezeichnet)
float3 worm = lerp(lerp(float3(0.30, 0.125, 0.030), float3(0.075, 0.026, 0.009), VR), float3(0.28, 0.125, 0.036), VA);
float3 cricket = lerp(lerp(float3(0.175, 0.102, 0.050), float3(0.026, 0.016, 0.010), VR), float3(0.140, 0.080, 0.038), VA);
cricket = lerp(cricket, float3(0.010, 0.008, 0.006), VG);
prey = D1 > 0.75 ? cricket : (D1 > 0.25 ? worm : prey);
prey *= 0.88 + 0.24 * D2;
prey = lerp(prey, float3(0.07, 0.055, 0.04) + prey * 0.2, D0); // zerkaut/alt: graubraun
// Kotfleck (Toilettenecke): dunkelbraun, frisch feucht glänzend, alt (D1) trocken und matt
float3 feces = lerp(float3(0.018, 0.012, 0.008), float3(0.035, 0.026, 0.018), D1);
feces = lerp(feces, feces * 0.7, VR);
// Schimmel: weißgrauer Rasen, mit dem Alter (D1) grünlich, Sporenköpfchen (VB) dunkel
float3 mold = lerp(float3(0.62, 0.62, 0.58), float3(0.30, 0.36, 0.22), D1);
mold = lerp(mold, lerp(float3(0.25, 0.25, 0.22), float3(0.05, 0.07, 0.04), D1), VB);
float3 col = D3 < 1.5 ? egg : (D3 < 2.5 ? larva : (D3 < 3.5 ? cocoon : (D3 < 4.5 ? aphid : (D3 < 5.5 ? prey : (D3 < 6.5 ? feces : mold)))));
// Feine Zeichnung der Insekten: zwei Lagen weiches Rauschen im Raum der Form (sonst glatt wie Plastik)
float grainy = 0.0;
if (D3 > 3.5 && D3 < 5.5)
{
    float amp = 0.62;
    float3 q = LP * 13.0 + D2 * 17.0;
    for (int o = 0; o < 2; o++)
    {
        float3 c0 = floor(q), t = q - c0;
        t = t * t * (3.0 - 2.0 * t);
        float n = 0.0;
        for (int k = 0; k < 8; k++)
        {
            float3 e = float3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
            float3 w = lerp(1.0 - t, t, e);
            n += w.x * w.y * w.z * frac(sin(dot(c0 + e, float3(12.99, 78.23, 37.72))) * 4375.85);
        }
        grainy += amp * (n * 2.0 - 1.0);
        q = q * 2.9 + 5.3; amp *= 0.62;
    }
    float much = D3 < 4.5 ? 0.30 : (D1 > 0.25 && D1 < 0.75 ? 0.10 : (D1 > 0.75 ? 0.42 : 0.22));
    col *= 1.0 + much * grainy * (1.0 - VG);
}
Rough = D3 < 1.5 ? 0.3 : (D3 < 2.5 ? 0.45 : (D3 < 3.5 ? 0.85 : (D3 < 4.5 ? 0.62 : (D3 < 5.5 ? (D1 > 0.25 && D1 < 0.75 ? 0.24 : lerp(0.42, 0.22, VG)) : (D3 < 6.5 ? lerp(0.25, 0.9, D1) : 0.95)))));
Rough = saturate(Rough + 0.12 * grainy);
// Sss geht an Opacity: 1 = deckend, kleiner = MEHR Licht scheint durch. Sub = Farbe dieses Lichts.
// Insekten und Kot sind deckend; nur Beine und Mehlwurm lassen etwas Licht in der eigenen Farbe durch.
bool dense = D3 > 3.5 && D3 < 6.5;
Sss = D3 < 2.5 ? 0.7 : (D3 < 3.5 ? 0.25 : (dense ? 1.0 : 0.4));
Sub = dense ? col * (D3 > 4.5 && D3 < 5.5 ? (D1 > 0.25 && D1 < 0.75 ? 0.30 : 0.15) : 0.05) * (1.0 - VG) : float3(0.85, 0.70, 0.50);
// Röntgen-Ansicht: Brut rosa, Läuse grün, Beute orange, Kot und Schimmel kaum sichtbar dunkel
if (X > 0.5)
{
    col = D3 < 3.5 ? float3(0.45, 0.06, 0.14) : (D3 < 4.5 ? float3(0.10, 0.30, 0.08) : (D3 < 5.5 ? float3(0.40, 0.18, 0.04) : float3(0.08, 0.08, 0.07)));
    Rough = 0.4; Sss = 0.1;
}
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
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "X", "LP"]])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    cu.set_editor_property("additional_outputs", [_custom_output("Rough", F1), _custom_output("Sss", F1),
                                                  _custom_output("Sub", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    try:
        lp = h["expr"](m, unreal.MaterialExpressionLocalPosition, -800, 580)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Brut-Material ohne Zeichnung: %s" % e)
        lp = h["const3"](m, (0.0, 0.0, 0.0), -800, 580)
    if not MEL.connect_material_expressions(lp, "", cu, "LP"):
        h["warn"]("Brut-Material: Lage in der Form nicht verbunden")
    _inputs(h, m, cu, -800, False)
    _xray(h, m, cu)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Sss", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(h["const1"](m, 0.5, -350, 250), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(cu, "Sub", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    return h["finish"](m)


def honey_material(h):
    """Honig/Zuckerwasser (Instanz-Daten 0 = 0) oder klares Wasser (Instanz-Daten 0 = 1, Trinktropfen, Wasserschale)."""
    m = h["new_material"]("M_AmeiseHonig")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    h["setp"](m, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    d = h["expr"](m, unreal.MaterialExpressionPerInstanceCustomData, -800, 0)
    h["setp"](d, "data_index", 0)

    def mix(a, b, y):
        lp = h["expr"](m, unreal.MaterialExpressionLinearInterpolate, -350, y)
        MEL.connect_material_expressions(a, "", lp, "A")
        MEL.connect_material_expressions(b, "", lp, "B")
        MEL.connect_material_expressions(d, "", lp, "Alpha")
        return lp

    col = mix(h["const3"](m, (0.55, 0.24, 0.02), -600, 0), h["const3"](m, (0.80, 0.86, 0.90), -600, 60), 0)
    opa = mix(h["const1"](m, 0.7, -600, 240), h["const1"](m, 0.25, -600, 300), 240)
    ior = mix(h["const1"](m, 1.49, -600, 340), h["const1"](m, 1.33, -600, 400), 340)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(h["const1"](m, 0.04, -350, 100), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.6, -350, 180), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(opa, "", unreal.MaterialProperty.MP_OPACITY)
    try:
        MEL.connect_material_property(ior, "", unreal.MaterialProperty.MP_REFRACTION)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Honig: Brechung nicht gesetzt: %s" % e)
    return h["finish"](m)


WING_HLSL = r"""
// Flügel der Geschlechtstiere: glasklar mit Rauchstich, Adern (VR) braun. U = (quer 0 Vorderrand..1, längs 0 Gelenk..1)
// D1 = wie stark der Flügel in der Tiefenunschärfe verblasst (Unreal zeichnet Durchsichtiges erst danach)
float3 c = lerp(float3(0.13, 0.115, 0.095), float3(0.05, 0.035, 0.02), VR);
Opac = lerp(0.07, 0.55, VR) * (1.0 - D1);
Rau = 0.4;
Spec = 0.25;
// D0 > 0: eine von vielen dünnen Lagen eines schlagenden Flügels (Schleier), D0 = Deckkraft. Weiche Ränder, keine Adern, kein Glanz
if (D0 > 0.0) {
    float weich = smoothstep(0.0, 0.40, U.x) * (1.0 - smoothstep(0.55, 1.0, U.x)) * smoothstep(0.08, 0.45, U.y) * (1.0 - smoothstep(0.70, 1.0, U.y));
    c = float3(0.10, 0.095, 0.088); Opac = D0 * weich; Rau = 0.9; Spec = 0.0;
}
if (X > 0.5) { c = float3(0.20, 0.20, 0.24); Opac = 0.25; }
Glow = c * 0.05 * X;
return c;
"""


def wing_material(h):
    m = h["new_material"]("M_AmeiseFluegel")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    h["setp"](m, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    h["setp"](m, "two_sided", True)  # Flügel-Form hat nur eine Lage
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 0)
    cu.set_editor_property("code", WING_HLSL)
    cu.set_editor_property("description", "Flügel: durchsichtig mit Adern")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "X", "U"]])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    cu.set_editor_property("additional_outputs", [_custom_output("Opac", F1), _custom_output("Rau", F1), _custom_output("Spec", F1),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _inputs(h, m, cu, -800, False)
    if not MEL.connect_material_expressions(h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -800, 600), "", cu, "U"):
        h["warn"]("Flügel: UV nicht verbunden")
    _xray(h, m, cu)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Opac", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(cu, "Rau", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Spec", unreal.MaterialProperty.MP_SPECULAR)
    return h["finish"](m)


def build(h):
    for f in (cuticle_material, brood_material, honey_material, wing_material):
        try:
            f(h)
        except Exception as e:  # noqa: BLE001  (ein fehlendes Material soll die anderen nicht verhindern)
            h["warn"]("%s fehlgeschlagen: %s" % (f.__name__, e))
    h["log"]("Ameisen-Materialien: M_AmeisePanzer, M_AmeiseBrut, M_AmeiseHonig, M_AmeiseFluegel")
