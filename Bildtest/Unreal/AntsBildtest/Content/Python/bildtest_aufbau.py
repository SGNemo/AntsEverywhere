# -*- coding: utf-8 -*-
"""
AntsEverywhere Bildtest (Unreal 5.9): baut die Terrarium-Szene aus den ColonyLab-Daten auf.

Liest aus dem Ordner "Daten" (neben den Ordnern "Unreal" und "Unity"):
  sand.glb, ameisen.glb, marker_*.glb (4 Punkte für die Lage), szene.json, Texturen/*.jpg|*.hdr
und legt an:
  /Game/Bildtest/Terrarium      die Szene (Level)
  /Game/Bildtest/Import/...     importierte Meshes und Texturen
  /Game/Bildtest/Materialien/   Sand (Fotos, triplanar wie der Unity-Shader), Glas, Ameise, Holz, ...

Wird beim ersten Öffnen automatisch ausgeführt (init_unreal.py) und kann über das Menü
"AntsEverywhere > Bildtest neu aufbauen" jederzeit wiederholt werden.
Alle Schritte schreiben ins Output Log (Zeilen beginnen mit "[Bildtest]").
"""
import json
import math
import os

import unreal

ROOT = "/Game/Bildtest"
LEVEL = ROOT + "/Terrarium"
IMPORT = ROOT + "/Import"
MATS = ROOT + "/Materialien"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


def done_marker():
    """Datei, die nach einem vollständigen Aufbau geschrieben wird (fehlt sie, baut init_unreal.py neu auf)."""
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Bildtest_fertig.txt")


def log(msg):
    unreal.log("[Bildtest] " + msg)


def warn(msg):
    unreal.log_warning("[Bildtest] " + msg)


# ---------------------------------------------------------------------------------------------- Pfade

def data_dir():
    """Sucht "Daten" (mit szene.json) neben/über dem Projekt, auch als "Bildtest/Daten"."""
    d = os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    tried = []
    for _ in range(6):
        for c in (os.path.join(d, "Daten"), os.path.join(d, "Bildtest", "Daten")):
            tried.append(c)
            if os.path.isfile(os.path.join(c, "szene.json")):
                return c
        parent = os.path.dirname(d)
        if parent == d:
            break
        d = parent
    raise RuntimeError("Ordner 'Daten' mit szene.json nicht gefunden. Gesucht in: " + ", ".join(tried[:6]))


# ---------------------------------------------------------------------------------------------- Import

def import_file(path, dest, name=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", dest)
    if name:
        task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    # nicht im Import speichern und nicht im Hintergrund importieren: sonst warten Skript und Speichern
    # aufeinander (Editor hing bei "Asset wird gespeichert … 72 %"). Gespeichert wird danach selbst.
    task.set_editor_property("save", False)
    task.set_editor_property("replace_existing", True)
    try:
        task.set_editor_property("async_", False)
    except Exception:  # noqa: BLE001
        pass
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    paths = list(task.get_editor_property("imported_object_paths") or [])
    if not paths:
        paths = list(EAL.list_assets(dest, recursive=True, include_folder=False))
    objs = []
    for p in paths:
        o = unreal.load_asset(p.split(".")[0] if "." in p.split("/")[-1] else p)
        if o is not None:
            objs.append(o)
    log("importiert %s -> %d Objekte" % (os.path.basename(path), len(objs)))
    return objs


def find_static_mesh(objs, dest):
    for o in objs:
        if isinstance(o, unreal.StaticMesh):
            return o
    for p in EAL.list_assets(dest, recursive=True, include_folder=False):
        o = unreal.load_asset(p)
        if isinstance(o, unreal.StaticMesh):
            return o
    raise RuntimeError("Kein Static Mesh in " + dest)


def import_mesh(path, dest):
    if EAL.does_directory_exist(dest):
        EAL.delete_directory(dest)
    mesh = find_static_mesh(import_file(path, dest), dest)
    # Kein Nanite: die Meshes sind klein (unter 1 Mio. Dreiecke), und der Sand-Shader nutzt Bildschirm-Ableitungen
    try:
        ns = mesh.get_editor_property("nanite_settings")
        if ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", False)
            mesh.set_editor_property("nanite_settings", ns)
    except Exception as e:  # noqa: BLE001
        warn("Nanite-Einstellung nicht änderbar: %s" % e)
    EAL.save_loaded_asset(mesh)
    return mesh


def import_texture(path, name, kind):
    """kind: color (sRGB), linear (Masken), vector (Normal-Map als unkomprimierte Rohwerte), normal (echte Normal-Map)"""
    dest = IMPORT + "/Texturen"
    asset_path = dest + "/" + name
    if EAL.does_asset_exist(asset_path):
        EAL.delete_asset(asset_path)
    objs = import_file(path, dest, name)
    tex = None
    for o in objs:
        if isinstance(o, unreal.Texture) and o.get_name() == name:
            tex = o
    if tex is None:
        tex = unreal.load_asset(asset_path)
    if tex is None:
        raise RuntimeError("Textur nicht importiert: " + path)
    if kind == "linear":
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    elif kind == "vector":
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    elif kind == "normal":
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("flip_green_channel", True)  # Poly-Haven-Datei ist OpenGL (Grün nach oben)
    EAL.save_loaded_asset(tex)
    return tex


# ---------------------------------------------------------------------------------------------- Materialien

def new_material(name):
    path = MATS + "/" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MATS, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def const3(mat, v, x, y):
    e = expr(mat, unreal.MaterialExpressionConstant3Vector, x, y)
    e.set_editor_property("constant", unreal.LinearColor(v[0], v[1], v[2], 1.0))
    return e


def const1(mat, v, x, y):
    e = expr(mat, unreal.MaterialExpressionConstant, x, y)
    e.set_editor_property("r", v)
    return e


def finish(mat):
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def simple_material(name, color, rough, specular=0.5, metallic=0.0, subsurface=None):
    m = new_material(name)
    MEL.connect_material_property(const3(m, color, -400, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(const1(m, rough, -400, 150), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(const1(m, specular, -400, 250), "", unreal.MaterialProperty.MP_SPECULAR)
    if metallic:
        MEL.connect_material_property(const1(m, metallic, -400, 350), "", unreal.MaterialProperty.MP_METALLIC)
    if subsurface is not None:
        try:
            m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
            MEL.connect_material_property(const3(m, subsurface, -400, 450), "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
            MEL.connect_material_property(const1(m, 0.35, -400, 550), "", unreal.MaterialProperty.MP_OPACITY)
        except Exception as e:  # noqa: BLE001
            warn("Subsurface nicht gesetzt: %s" % e)
    return finish(m)


# Gleiche Rechnung wie Assets/AntSim/Shaders/AntSimSand.shader (Unity), umgestellt auf Unreal (Z oben, UV-Ursprung oben links).
SAND_HLSL = r"""
#if RAYHITGROUPSHADER || COMPUTESHADER
#define BTS(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, 0)
#else
#define BTS(T, uv) Texture2DSample(T, T##Sampler, uv)
#endif
const float DetailTile = 3.5, MicroScale = 7.3, MicroStrength = 0.45, MacroTile = 23.0;
const float3 DetailMean = float3(0.3156, 0.2556, 0.165);
const float Brightness = 0.8, GrainColor = 0.75, NormalStrength = 1.0, AOStrength = 1.0;
const float WetDarken = 0.42, WetSmooth = 0.55, Sharp = 6.0;

float3 n = normalize(N);
float3 w = pow(abs(n), Sharp); w /= max(w.x + w.y + w.z, 1e-5);
float3 pd = P / DetailTile;
float2 uvX = pd.yz;
float2 uvY = pd.xz + float2(0.37, 0.71);
float2 uvZ = pd.xy + float2(0.53, 0.19);

float3 detail = BTS(DetA, uvX).rgb * w.x + BTS(DetA, uvY).rgb * w.y + BTS(DetA, uvZ).rgb * w.z;
float3 arm = BTS(DetARM, uvX).rgb * w.x + BTS(DetARM, uvY).rgb * w.y + BTS(DetARM, uvZ).rgb * w.z;

float micro = 0.0;
#if PIXELSHADER && !RAYHITGROUPSHADER
float tpp = length(fwidth(pd)) * 2048.0;
micro = saturate(1.5 - tpp) * MicroStrength;
#endif
float2 mo = float2(0.31, 0.83);
float3 microAlb = BTS(DetA, uvX * MicroScale + mo).rgb * w.x + BTS(DetA, uvY * MicroScale + mo).rgb * w.y + BTS(DetA, uvZ * MicroScale + mo).rgb * w.z;
float microLum = dot(microAlb, float3(0.3, 0.5, 0.2)) / max(dot(DetailMean, float3(0.3, 0.5, 0.2)), 1e-3);
detail *= lerp(1.0, microLum, micro);

// Relief: Normal-Map (OpenGL, Grün = Bild oben) je Projektion, "Whiteout"-Mischung
float2 bX = (BTS(DetN, uvX).xy * 2.0 - 1.0) * NormalStrength; float zX = sqrt(1.0 - saturate(dot(bX, bX)));
float2 bY = (BTS(DetN, uvY).xy * 2.0 - 1.0) * NormalStrength; float zY = sqrt(1.0 - saturate(dot(bY, bY)));
float2 bZ = (BTS(DetN, uvZ).xy * 2.0 - 1.0) * NormalStrength; float zZ = sqrt(1.0 - saturate(dot(bZ, bZ)));
bX += (BTS(DetN, uvX * MicroScale + mo).xy * 2.0 - 1.0) * micro;
bY += (BTS(DetN, uvY * MicroScale + mo).xy * 2.0 - 1.0) * micro;
bZ += (BTS(DetN, uvZ * MicroScale + mo).xy * 2.0 - 1.0) * micro;
// Bild-rechts = +u-Achse, Bild-oben = -v-Achse (Unreal-UVs laufen nach unten)
float3 tX = float3(bX.x + n.y, bX.y - n.z, abs(zX) * n.x);
float3 tY = float3(bY.x + n.x, bY.y - n.z, abs(zY) * n.y);
float3 tZ = float3(bZ.x + n.x, bZ.y - n.y, abs(zZ) * n.z);
float3 nb = normalize(float3(tX.z, tX.x, -tX.y) * w.x + float3(tY.x, tY.z, -tY.y) * w.y + float3(tZ.x, -tZ.y, tZ.z) * w.z);

// Farbe: großflächiger brauner Sand, Körner liefern Struktur und Farbunterschiede
float3 pm = P / MacroTile;
float3 macro = BTS(Mac, pm.yz).rgb * w.x + BTS(Mac, pm.xz).rgb * w.y + BTS(Mac, pm.xy).rgb * w.z;
float3 grainRel = detail / max(DetailMean, 1e-3);
float grainLum = dot(grainRel, float3(0.3, 0.5, 0.2));
grainRel = lerp(grainLum.xxx, grainRel, GrainColor);
float3 albedo = macro * grainRel * Brightness;

// Feuchte und lose Krümel aus UV 0 (aus der Simulation)
float moist = saturate(W.x);
float loose = saturate(W.y);
float wet = smoothstep(0.1, 0.9, moist);
albedo *= lerp(1.0, WetDarken, wet);
albedo = lerp(albedo, albedo * albedo / max(dot(albedo, float3(0.33, 0.33, 0.34)), 1e-3) * 0.9, wet * 0.25);
albedo *= lerp(1.0, 1.08, loose * (1.0 - wet));

float occlusion = lerp(1.0, arm.r, AOStrength) * lerp(1.0, 0.85, loose);
float smoothness = saturate((1.0 - arm.g) + WetSmooth * wet * wet);

NormalWS = nb;
Rough = saturate(1.0 - smoothness);
AO = occlusion;
#undef BTS
return albedo;
"""


def custom_input(name):
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", name)
    return ci


def custom_output(name, typ):
    co = unreal.CustomOutput()
    co.set_editor_property("output_name", name)
    co.set_editor_property("output_type", typ)
    return co


def tex_object(mat, tex, sampler, x, y, pname):
    e = expr(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    e.set_editor_property("parameter_name", pname)
    e.set_editor_property("texture", tex)
    e.set_editor_property("sampler_type", sampler)
    return e


def sand_material(tex):
    m = new_material("M_Sand")
    m.set_editor_property("tangent_space_normal", False)
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    cu.set_editor_property("code", SAND_HLSL)
    cu.set_editor_property("description", "Sand triplanar (wie Unity AntSim/Sand)")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    names = ["P", "N", "W", "DetA", "DetN", "DetARM", "Mac"]
    cu.set_editor_property("inputs", [custom_input(n) for n in names])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    cu.set_editor_property("additional_outputs", [custom_output("NormalWS", F3), custom_output("Rough", F1), custom_output("AO", F1)])
    try:
        cu.set_editor_property("show_code", False)
    except Exception:  # noqa: BLE001
        pass

    # Mesh-Koordinaten (cm) statt Weltposition: das Sand-Mesh steht unverschoben im Ursprung, und so
    # bleibt der Wert ein normales float3 (Weltpositionen sind in UE5 "Large World Coordinates")
    wp = expr(m, unreal.MaterialExpressionLocalPosition, -800, -200)
    vn = expr(m, unreal.MaterialExpressionVertexNormalWS, -800, -100)
    uv = expr(m, unreal.MaterialExpressionTextureCoordinate, -800, 0)
    S = unreal.MaterialSamplerType
    tA = tex_object(m, tex["detA"], S.SAMPLERTYPE_COLOR, -800, 100, "Koerner_Farbe")
    tN = tex_object(m, tex["detN"], S.SAMPLERTYPE_LINEAR_COLOR, -800, 250, "Koerner_Relief")
    tR = tex_object(m, tex["detARM"], S.SAMPLERTYPE_MASKS, -800, 400, "Koerner_AO_Rauheit")
    tM = tex_object(m, tex["mac"], S.SAMPLERTYPE_COLOR, -800, 550, "Sandfarbe")
    for src, name in ((wp, "P"), (vn, "N"), (uv, "W"), (tA, "DetA"), (tN, "DetN"), (tR, "DetARM"), (tM, "Mac")):
        if not MEL.connect_material_expressions(src, "", cu, name):
            warn("Sand: Eingang %s nicht verbunden" % name)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(const1(m, 0.5, -300, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    return finish(m)


def glass_material():
    m = new_material("M_Glas")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try:
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    except Exception as e:  # noqa: BLE001
        warn("Glas-Lichtmodus: %s" % e)
    MEL.connect_material_property(const3(m, (0.9, 0.95, 0.95), -400, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(const1(m, 0.05, -400, 100), "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(const1(m, 0.02, -400, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(const1(m, 0.5, -400, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    return finish(m)


def wood_material(tex):
    m = new_material("M_Holz")
    wp = expr(m, unreal.MaterialExpressionWorldPosition, -900, 0)
    mask = expr(m, unreal.MaterialExpressionComponentMask, -750, 0)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    mask.set_editor_property("b", False)
    mask.set_editor_property("a", False)
    div = expr(m, unreal.MaterialExpressionDivide, -600, 0)
    div.set_editor_property("const_b", 40.0)  # eine Holz-Kachel = 40 cm
    MEL.connect_material_expressions(wp, "", mask, "")
    MEL.connect_material_expressions(mask, "", div, "A")
    S = unreal.MaterialSamplerType
    outs = []
    for i, (key, sampler) in enumerate((("diff", S.SAMPLERTYPE_COLOR), ("nor", S.SAMPLERTYPE_NORMAL), ("arm", S.SAMPLERTYPE_MASKS))):
        ts = expr(m, unreal.MaterialExpressionTextureSample, -400, i * 250)
        ts.set_editor_property("texture", tex[key])
        ts.set_editor_property("sampler_type", sampler)
        MEL.connect_material_expressions(div, "", ts, "UVs")
        outs.append(ts)
    MEL.connect_material_property(outs[0], "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(outs[1], "RGB", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(outs[2], "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(const1(m, 0.6, -400, 800), "", unreal.MaterialProperty.MP_ROUGHNESS)  # wie Unity (Glätte 0,4)
    return finish(m)


def backdrop_material(cube):
    """Zimmer im Hintergrund: das HDRI-Foto auf einer großen Kugel (nur Anzeige, wirft kein Licht)."""
    m = new_material("M_Zimmer")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    cv = expr(m, unreal.MaterialExpressionCameraVectorWS, -800, 0)
    neg = expr(m, unreal.MaterialExpressionMultiply, -650, 0)
    neg.set_editor_property("const_b", -1.0)
    MEL.connect_material_expressions(cv, "", neg, "A")
    ts = expr(m, unreal.MaterialExpressionTextureSample, -450, 0)
    ts.set_editor_property("texture", cube)
    try:
        ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    except Exception:  # noqa: BLE001
        pass
    MEL.connect_material_expressions(neg, "", ts, "UVs")
    MEL.connect_material_property(ts, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


# ---------------------------------------------------------------------------------------------- Szene

class Frame:
    """Umrechnung Simulations-Koordinaten (cm, y oben, -z vorne) -> Unreal-Welt, aus den drei Markern bestimmt."""

    def __init__(self, o, f, u, r, width, depth, height):
        self.o = o
        self.ez = (o - f) * (1.0 / (depth * 0.5))  # Marker "vorne" liegt bei z = -tiefe/2
        self.ey = (u - o) * (1.0 / height)         # Marker "oben" bei y = höhe
        self.ex = (r - o) * (1.0 / (width * 0.5))  # Marker "rechts" bei x = breite/2
        self.s = self.ey.length()
        log("Lage: Mitte %s, x %s, y %s, z %s, Maßstab %.3f" % (o, self.ex, self.ey, self.ez, self.s))

    def p(self, v):
        return self.o + self.ex * v[0] + self.ey * v[1] + self.ez * v[2]

    def d(self, v):
        return self.ex * v[0] + self.ey * v[1] + self.ez * v[2]

    def rot_box(self):
        # lokales X = Sim-x, lokales Z = Sim-y (oben); lokales Y ist dann ±Sim-z (Würfel ist symmetrisch)
        return unreal.MathLibrary.make_rot_from_xz(self.ex, self.ey)

    def look(self, pos, target):
        return unreal.MathLibrary.find_look_at_rotation(self.p(pos), self.p(target))


def marker_center(path, dest):
    mesh = import_mesh(path, dest)
    b = mesh.get_bounds()
    c = b.origin
    return unreal.Vector(c.x, c.y, c.z)


def spawn(cls, loc, rot=None, label=None):
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    a = sub.spawn_actor_from_class(cls, loc, rot or unreal.Rotator(0, 0, 0))
    if label:
        a.set_actor_label(label)
    return a


def mesh_actor(mesh, loc, rot, scale, mat, label, shadows=True):
    a = spawn(unreal.StaticMeshActor, loc, rot, label)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    a.set_actor_scale3d(scale)
    if mat is not None:
        for i in range(max(1, c.get_num_materials())):
            c.set_material(i, mat)
    c.set_editor_property("cast_shadow", shadows)
    return a


def build():
    if os.path.exists(done_marker()):
        os.remove(done_marker())
    data = data_dir()
    log("Daten: " + data)
    with open(os.path.join(data, "szene.json"), "r", encoding="utf-8") as f:
        scene = json.load(f)
    texdir = os.path.join(data, "Texturen")

    if not EAL.does_directory_exist(MATS):
        EAL.make_directory(MATS)

    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        les.load_level(LEVEL)
        # alte Szene leeren
        sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        for a in sub.get_all_level_actors():
            try:
                sub.destroy_actor(a)
            except Exception:  # noqa: BLE001
                pass
    else:
        les.new_level(LEVEL)

    # --- Lage bestimmen (Marker) -----------------------------------------------------------
    w, h, d = scene["innen"]
    o = marker_center(os.path.join(data, "marker_mitte.glb"), IMPORT + "/Marker_Mitte")
    fv = marker_center(os.path.join(data, "marker_vorne.glb"), IMPORT + "/Marker_Vorne")
    up = marker_center(os.path.join(data, "marker_oben.glb"), IMPORT + "/Marker_Oben")
    rt = marker_center(os.path.join(data, "marker_rechts.glb"), IMPORT + "/Marker_Rechts")
    fr = Frame(o, fv, up, rt, w, d, h)
    for mname in ("Marker_Mitte", "Marker_Vorne", "Marker_Oben", "Marker_Rechts"):
        EAL.delete_directory(IMPORT + "/" + mname)

    # --- Texturen -------------------------------------------------------------------------------
    tex = {
        "detA": import_texture(os.path.join(texdir, "SandDetail_Albedo.jpg"), "T_SandDetail_Albedo", "color"),
        "detN": import_texture(os.path.join(texdir, "SandDetail_Normal.jpg"), "T_SandDetail_Normal", "vector"),
        "detARM": import_texture(os.path.join(texdir, "SandDetail_ARM.jpg"), "T_SandDetail_ARM", "linear"),
        "mac": import_texture(os.path.join(texdir, "SandMacro_Albedo.jpg"), "T_SandMacro_Albedo", "color"),
        "diff": import_texture(os.path.join(texdir, "oak_veneer_01_diff_1k.jpg"), "T_Holz_Farbe", "color"),
        "nor": import_texture(os.path.join(texdir, "oak_veneer_01_nor_gl_1k.jpg"), "T_Holz_Normal", "normal"),
        "arm": import_texture(os.path.join(texdir, "oak_veneer_01_arm_1k.jpg"), "T_Holz_ARM", "linear"),
    }
    hdri = None
    try:
        objs = import_file(os.path.join(texdir, "lebombo_2k.hdr"), IMPORT + "/Texturen", "T_Zimmer_HDRI")
        for x in objs:
            if isinstance(x, unreal.TextureCube):
                hdri = x
        if hdri is None:
            x = unreal.load_asset(IMPORT + "/Texturen/T_Zimmer_HDRI")
            if isinstance(x, unreal.TextureCube):
                hdri = x
        if hdri is None:
            warn("HDRI wurde nicht als Cubemap importiert – Himmel wird stattdessen live erfasst")
    except Exception as e:  # noqa: BLE001
        warn("HDRI-Import fehlgeschlagen: %s" % e)

    # --- Materialien ----------------------------------------------------------------------------
    m_sand = sand_material(tex)
    m_glas = glass_material()
    m_holz = wood_material(tex)
    # Farben wie im Unity-Prototyp (dort sRGB angegeben, hier linear umgerechnet)
    m_ameise = simple_material("M_Ameise", (0.0039, 0.0035, 0.0031), 0.35, 0.5)
    m_jung = simple_material("M_Jungtier", (0.147, 0.089, 0.055), 0.45, 0.5)
    m_brut = simple_material("M_Brut", (0.85, 0.79, 0.60), 0.5, 0.4, subsurface=(0.9, 0.75, 0.5))
    m_korn = simple_material("M_Korn", (0.21, 0.12, 0.055), 0.85, 0.4)
    m_rahmen = simple_material("M_Rahmen", (0.02, 0.02, 0.022), 0.35, 0.5)
    by_slot = {"ameise": m_ameise, "koenigin": m_ameise, "jungtier": m_jung, "brut": m_brut, "korn": m_korn}

    # --- Meshes ---------------------------------------------------------------------------------
    sand = import_mesh(os.path.join(data, "sand.glb"), IMPORT + "/Sand")
    ants = import_mesh(os.path.join(data, "ameisen.glb"), IMPORT + "/Ameisen")
    a = mesh_actor(sand, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), m_sand, "Sand")
    a = mesh_actor(ants, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), None, "Ameisen")
    comp = a.static_mesh_component
    for i, slot in enumerate(ants.get_editor_property("static_materials")):
        nm = str(slot.get_editor_property("material_slot_name")).lower()
        mat = None
        for key, mm in by_slot.items():
            if key in nm:
                mat = mm
        if mat is None:
            imp = slot.get_editor_property("imported_material_slot_name")
            nm2 = str(imp).lower() if imp else ""
            for key, mm in by_slot.items():
                if key in nm2:
                    mat = mm
        if mat is None:
            warn("Material-Platz '%s' unbekannt, nehme Ameise" % nm)
            mat = m_ameise
        comp.set_material(i, mat)

    # --- Glaskasten, Rahmen, Tisch -------------------------------------------------------
    cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    rot = fr.rot_box()
    s = fr.s
    glass = scene.get("glasdicke", 0.3)
    bar = scene.get("rahmen", 0.35)

    def box(label, c, size, mat, shadows=True):
        # Würfel ist 100 cm groß; lokale Achsen: X = Sim-x, Y = Sim-z, Z = Sim-y
        return mesh_actor(cube, fr.p(c), rot, unreal.Vector(size[0] * s / 100.0, size[2] * s / 100.0, size[1] * s / 100.0), mat, label, shadows)

    box("Glas_Vorne", (0, h / 2, -d / 2 - glass / 2), (w, h, glass), m_glas, False)
    box("Glas_Hinten", (0, h / 2, d / 2 + glass / 2), (w, h, glass), m_glas, False)
    box("Glas_Links", (-w / 2 - glass / 2, h / 2, 0), (glass, h, d), m_glas, False)
    box("Glas_Rechts", (w / 2 + glass / 2, h / 2, 0), (glass, h, d), m_glas, False)
    hx, hz = w / 2 + bar / 2, d / 2 + bar / 2
    for sx in (-1, 1):
        for sz in (-1, 1):
            box("Rahmen_Kante", (sx * hx, h / 2, sz * hz), (bar, h, bar), m_rahmen)
    for y in (-bar / 2, h + bar / 2):
        box("Rahmen_Kante", (0, y, -hz), (w + bar * 2, bar, bar), m_rahmen)
        box("Rahmen_Kante", (0, y, hz), (w + bar * 2, bar, bar), m_rahmen)
        box("Rahmen_Kante", (-hx, y, 0), (bar, bar, d), m_rahmen)
        box("Rahmen_Kante", (hx, y, 0), (bar, bar, d), m_rahmen)
    box("Bodenplatte", (0, -bar / 2, 0), (w, bar, d), m_rahmen)
    box("Tisch", (0, -bar - 1.5, 0), (w * 5, 3, d * 6), m_holz)

    # --- Licht ------------------------------------------------------------------------------------
    # gleiche Helligkeiten wie die Unity-Szene: Himmel = HDRI 1:1, Fenster-Sonne, Schreibtischlampe
    sky = spawn(unreal.SkyLight, fr.p((0, h + 20, 0)), None, "Himmel_Zimmer")
    sc = sky.light_component
    sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sc.set_editor_property("real_time_capture", hdri is None)
    if hdri is not None:
        sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        sc.set_editor_property("cubemap", hdri)
    sc.set_editor_property("intensity", 1.0)
    try:
        sc.recapture_sky()
    except Exception:  # noqa: BLE001
        pass
    if hdri is None:
        spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), None, "Himmel")

    sun_dir = fr.d((0.45, -0.57, 0.68))  # Licht fällt von vorne links oben ein (wie Unity: Euler 35°, 33°)
    sun = spawn(unreal.DirectionalLight, fr.p((0, h, 0)), unreal.MathLibrary.make_rot_from_x(sun_dir), "Fensterlicht")
    lc = sun.light_component
    lc.set_editor_property("intensity", 4.7)  # Lux; = 1,5 in Unity (π × 1,5)
    lc.set_editor_property("source_angle", 0.53)
    lc.set_editor_property("light_color", unreal.Color(242, 250, 255, 255))
    lc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    try:
        lc.set_editor_property("atmosphere_sun_light", hdri is None)
    except Exception:  # noqa: BLE001
        pass

    cams = {c["name"]: c for c in scene["kameras"]}
    nah = cams.get("Kamera_Nah")
    lamp_pos = tuple(scene.get("lampe", (-14.0, 36.0, -26.0)))
    lamp_target = tuple(scene.get("lampe_ziel", nah["ziel"] if nah else (0, scene.get("erdhoehe", 12) * 0.6, -d / 2)))
    lamp = spawn(unreal.SpotLight, fr.p(lamp_pos), fr.look(lamp_pos, lamp_target), "Lampe")
    pc = lamp.light_component
    pc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    dist_m = math.dist(lamp_pos, lamp_target) / 100.0
    pc.set_editor_property("intensity", 3.77 * dist_m * dist_m)  # ≈ 3,8 Lux am Nest (= 1,2 in Unity)
    pc.set_editor_property("outer_cone_angle", 38.0)
    pc.set_editor_property("inner_cone_angle", 20.0)
    pc.set_editor_property("source_radius", 2.0)
    pc.set_editor_property("soft_source_radius", 2.0)
    pc.set_editor_property("attenuation_radius", 300.0)
    pc.set_editor_property("temperature", 3600.0)
    pc.set_editor_property("use_temperature", True)
    try:
        pc.set_editor_property("allow_mega_lights", True)
    except Exception as e:  # noqa: BLE001
        warn("MegaLights an der Lampe: %s" % e)

    # Hintergrund: Zimmer-Foto auf großer Kugel (leuchtet nicht ins Bild hinein)
    if hdri is not None:
        sphere = unreal.load_asset("/Engine/BasicShapes/Sphere")
        bg = mesh_actor(sphere, fr.p((0, 10, 0)), unreal.Rotator(0, 0, 0), unreal.Vector(60, 60, 60), backdrop_material(hdri), "Zimmer_Hintergrund", False)
        c = bg.static_mesh_component
        for prop, val in (("affect_dynamic_indirect_lighting", False), ("affect_distance_field_lighting", False),
                          ("visible_in_ray_tracing", False), ("cast_shadow", False)):
            try:
                c.set_editor_property(prop, val)
            except Exception:  # noqa: BLE001
                pass

    # --- Nachbearbeitung -----------------------------------------------------------------------
    ppv = spawn(unreal.PostProcessVolume, fr.p((0, h / 2, 0)), None, "Nachbearbeitung")
    ppv.set_editor_property("unbound", True)
    st = ppv.get_editor_property("settings")
    def enum(cls, name):
        try:
            return getattr(getattr(unreal, cls), name)
        except Exception:  # noqa: BLE001
            return None

    pairs = [
        ("dynamic_global_illumination_method", enum("DynamicGlobalIlluminationMethod", "LUMEN")),
        ("reflection_method", enum("ReflectionMethod", "LUMEN")),
        ("lumen_scene_lighting_quality", 2.0),
        ("lumen_scene_detail", 2.0),
        ("lumen_final_gather_quality", 2.0),
        ("lumen_reflection_quality", 2.0),
        ("lumen_ray_lighting_mode", enum("LumenRayLightingModeOverride", "HIT_LIGHTING_FOR_REFLECTIONS")),
        ("lumen_max_trace_distance", 2000.0),
        # feste Belichtung wie in Unity (dort keine Automatik): Bildwert = Leuchtdichte × 1
        ("auto_exposure_method", enum("AutoExposureMethod", "AEM_MANUAL")),
        ("auto_exposure_apply_physical_camera_exposure", False),
        ("auto_exposure_bias", 0.26),
        ("bloom_intensity", 0.3),
        ("vignette_intensity", 0.25),
        ("film_grain_intensity", 0.0),
    ]
    for prop, val in pairs:
        if val is None:
            warn("Nachbearbeitung %s: Wert in dieser Version unbekannt, übersprungen" % prop)
            continue
        try:
            st.set_editor_property(prop, val)
            st.set_editor_property("override_" + prop, True)
        except Exception as e:  # noqa: BLE001
            warn("Nachbearbeitung %s: %s" % (prop, e))
    ppv.set_editor_property("settings", st)

    # --- Kameras -------------------------------------------------------------------------------
    first = None
    for c in scene["kameras"]:
        cam = spawn(unreal.CineCameraActor, fr.p(c["pos"]), fr.look(c["pos"], c["ziel"]), c["name"])
        cc = cam.get_cine_camera_component()
        fb = cc.get_editor_property("filmback")
        fb.set_editor_property("sensor_width", 36.0)
        fb.set_editor_property("sensor_height", 20.25)
        cc.set_editor_property("filmback", fb)
        cc.set_editor_property("current_focal_length", float(c["brennweite"]))
        cc.set_editor_property("current_aperture", float(c["blende"]) * (2.0 if c["name"] == "Kamera_Nah" else 1.0))
        fs = cc.get_editor_property("focus_settings")
        fs.set_editor_property("focus_method", unreal.CameraFocusMethod.MANUAL)
        fs.set_editor_property("manual_focus_distance", math.dist(c["pos"], c["ziel"]) * s)
        cc.set_editor_property("focus_settings", fs)
        if first is None:
            first = cam
            try:
                cam.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)
            except Exception as e:  # noqa: BLE001
                warn("Kamera für Play: %s" % e)
    spawn(unreal.PlayerStart, fr.p((0, 30, -60)), None, "Start")

    les.save_current_level()
    unreal.EditorAssetLibrary.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
    if first is not None:
        try:
            les.pilot_level_actor(first)
        except Exception:  # noqa: BLE001
            pass
    with open(done_marker(), "w", encoding="utf-8") as f:
        f.write("Szene aufgebaut\n")
    log("fertig: Szene %s gespeichert (%d Ameisen, %.1f h simuliert)" % (LEVEL, scene.get("ameisen", 0), scene.get("stunden", 0)))
    unreal.EditorDialog.show_message("AntsEverywhere Bildtest",
                                     "Die Szene ist aufgebaut und gespeichert.\n\n"
                                     "Die Ansicht zeigt jetzt die Nahaufnahme-Kamera. Weitere Kameras: im Fenster 'Outliner' "
                                     "rechts auf Kamera_Total / Kamera_Seite / Kamera_Oben rechtsklicken -> 'Pilot'.\n"
                                     "Oben 'Play' (grüner Pfeil) zeigt die Nahaufnahme im Spiel-Modus.",
                                     unreal.AppMsgType.OK)
