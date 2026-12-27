# -*- coding: utf-8 -*-
"""
AntsEverywhere (Unreal 5.9): legt Materialien und die Terrarium-Szene an.

Die Simulation selbst (Sand, Ameisen) rechnet der C++-Actor AAntTerrarium live; dieses Skript baut nur, was
Unreal als Datei (Asset) braucht und was sich in C++ schlecht beschreiben lässt:
  /Game/AntsEverywhere/Texturen/     Sand-Fotos, Holz, Zimmer-Foto (aus Rohdaten/Texturen)
  /Game/AntsEverywhere/Materialien/  M_Sand (Fotos, triplanar, Feuchte aus UV 0), M_Roentgen, M_Glas, M_Holz,
                                     M_Rahmen, M_Ameise, M_Jungtier, M_Brut, M_Korn, M_Honig, M_Duft, M_Zimmer
  /Game/AntsEverywhere/Terrarium     die Szene: Terrarium-Actor, Licht (Fenster, Zimmer, Schreibtischlampe),
                                     Zimmer-Hintergrund, Nachbearbeitung
Der C++-Actor lädt die Materialien selbst aus dem Ordner (Namen siehe AAntTerrarium::LoadDefaultMaterials).

Läuft automatisch beim Öffnen (init_unreal.py), wenn die Szene fehlt oder VERSION neuer ist als beim letzten
Aufbau, und jederzeit über das Menü "AntsEverywhere > Szene neu aufbauen".
Alle Schritte schreiben ins Output Log (Zeilen beginnen mit "[AntsEverywhere]").

Erweiterung durch andere Teile des Projekts: Liegt neben dieser Datei ae_materialien_ameisen.py mit einer
Funktion build(h), wird sie nach den eigenen Materialien aufgerufen; h enthält die Hilfsfunktionen unten
(new_material, expr, const1, const3, finish, simple_material, import_texture, log, warn, MATS, TEX).
Die Deko (Moos, Kies, Steine, Pflanzen) importiert ae_deko.py nach /Game/AntsEverywhere/Deko, die Sommerwiese fürs Intro ae_wiese.py,
Geräusche und Musik ae_ton.py nach /Game/AntsEverywhere/Ton.

Unreal-Fallen (aus dem Bildtest gelernt): nie während einer Python-Schleife speichern (Editor hängt), darum
ist build() ein Generator, der zwischen den Schritten Frames abgibt; DirectionalLight heißt light_source_angle;
Nahgrenze 2 mm (DefaultEngine.ini NearClipPlane=0.2).
"""
import math
import os
import re

import unreal

VERSION = 139  # erhöhen, wenn sich Materialien oder Szene ändern: dann baut der Editor beim nächsten Öffnen neu auf

ROOT = "/Game/AntsEverywhere"
LEVEL = ROOT + "/Terrarium"
MATS = ROOT + "/Materialien"
TEX = ROOT + "/Texturen"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


def _soil_size():
    """Innenmaße in cm aus SimCore/include/antsim/SoilSettings.h, damit Licht und Kamera zum Kern passen:
    (Breite = Unreal Y, Tiefe = Unreal X, Höhe = Z, Erde). Ist die Datei nicht lesbar, gelten die Standardmaße."""
    default = (20.0, 12.0, 26.0, 20.0)
    path = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                        "..", "..", "SimCore", "include", "antsim", "SoilSettings.h")
    try:
        with open(path, encoding="utf-8") as f:
            text = f.read()
        cell = float(re.search(r"\bcellSize\s*=\s*([0-9.]+)", text).group(1))
        return tuple(int(re.search(r"\b%s\s*=\s*(\d+)" % n, text).group(1)) * cell
                     for n in ("sizeX", "sizeZ", "sizeY", "soilHeight"))
    except Exception as e:  # noqa: BLE001
        unreal.log_warning("AntsEverywhere: Maße aus SoilSettings.h nicht lesbar (%s), nehme %s" % (e, default))
        return default


# Der Terrarium-Actor steht im Ursprung; Innenraum X -DEPTH/2..DEPTH/2, Y -WIDTH/2..WIDTH/2, Z 0..HEIGHT (siehe SimSpace.h).
WIDTH, DEPTH, HEIGHT, SOIL = _soil_size()


def done_marker():
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "AntsEverywhere_aufgebaut.txt")


def built_version():
    try:
        with open(done_marker(), "r", encoding="utf-8") as f:
            return int(f.read().split()[0])
    except Exception:  # noqa: BLE001
        return 0


def log(msg):
    unreal.log("[AntsEverywhere] " + msg)


def warn(msg):
    unreal.log_warning("[AntsEverywhere] " + msg)


def raw_dir():
    """Rohdaten/Texturen im Projektordner."""
    d = os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    p = os.path.join(d, "Rohdaten", "Texturen")
    if not os.path.isdir(p):
        raise RuntimeError("Ordner fehlt: " + p)
    return p


# ---------------------------------------------------------------------------------------------- Import

def import_file(path, dest, name=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", dest)
    if name:
        task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)  # gespeichert wird am Ende in Ruhe (sonst hängt der Editor)
    task.set_editor_property("replace_existing", True)
    try:
        task.set_editor_property("async_", False)
    except Exception:  # noqa: BLE001
        pass
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    objs = []
    for p in list(task.get_editor_property("imported_object_paths") or []):
        o = unreal.load_asset(p)
        if o is not None:
            objs.append(o)
    log("importiert %s -> %d Objekte" % (os.path.basename(path), len(objs)))
    return objs


def import_texture(path, name, kind):
    """kind: color (sRGB), linear (Masken), vector (Normal-Map als Rohwerte), normal (echte Normal-Map, OpenGL)"""
    asset_path = TEX + "/" + name
    if EAL.does_asset_exist(asset_path):
        EAL.delete_asset(asset_path)
    objs = import_file(path, TEX, name)
    tex = next((o for o in objs if isinstance(o, unreal.Texture)), None) or unreal.load_asset(asset_path)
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
        tex.set_editor_property("flip_green_channel", True)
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


def scalar_param(mat, name, v, x, y):
    e = expr(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", v)
    return e


def vector_param(mat, name, v, x, y):
    e = expr(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(v[0], v[1], v[2], 1.0))
    return e


def finish(mat):
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    return mat


def setp(obj, prop, val):
    """Setzt eine Eigenschaft; heißt sie in dieser Unreal-Version anders, nur Warnung statt Abbruch."""
    try:
        obj.set_editor_property(prop, val)
    except Exception as e:  # noqa: BLE001
        warn("%s.%s nicht gesetzt: %s" % (type(obj).__name__, prop, e))


def use_with_instancing(m):
    """Für Ameisen, Brut, Körner und Duftpunkte (Instanced Static Mesh)."""
    setp(m, "used_with_instanced_static_meshes", True)


def simple_material(name, color, rough, specular=0.5, metallic=0.0, subsurface=None, instanced=True):
    m = new_material(name)
    if instanced:
        use_with_instancing(m)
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


# Gleiche Rechnung wie der Sand-Shader des früheren Unity-Prototyps und der Bildtest (beide nicht mehr im Repo).
SAND_HLSL = r"""
#if RAYHITGROUPSHADER || COMPUTESHADER
#define BTS(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, 0)
#define BTG(T, uv, dx, dy) Texture2DSampleLevel(T, T##Sampler, uv, 0)
#else
#define BTS(T, uv) Texture2DSample(T, T##Sampler, uv)
#define BTG(T, uv, dx, dy) T.SampleGrad(T##Sampler, uv, dx, dy)
#endif
// Kachel des Krümel-Fotos in cm und wie viel kleiner das zweite Foto für die Nahsicht liegt (krumm: keine Wiederholung)
const float DetailTile = 5.0, MicroScale = 4.37, MicroStrength = 1.0, MacroTile = 23.0, Wechsel = 0.42;
const float3 DetailMean = float3(0.25, 0.25, 0.25);
const float GrainColor = 0.6, NormalStrength = 1.0, AOStrength = 1.0;
const float WetDarken = 0.5, WetSmooth = 0.55, Sharp = 10.0;

float3 n = normalize(N);
#if PIXELSHADER && !RAYHITGROUPSHADER
// Schnittflächen am Beckenrand sind ganz eben, die Ecken des Netzes zeigen dort aber schräg nach außen: Das gab an jeder Kante
// eine feine dunkle Linie. Auf ebenen Flächen gilt darum die Richtung der Fläche selbst (ganz nah reicht die Genauigkeit nicht)
float3 nf = cross(ddx(P), ddy(P));
nf /= max(length(nf), 1e-12);
float flach = step(0.9998, max(abs(nf.x), abs(nf.y))) * smoothstep(0.001, 0.003, length(fwidth(P)));
n = normalize(lerp(n, dot(nf, n) < 0.0 ? -nf : nf, flach));
// Natur: Zum Beckenrand hin nähert sich die Feuchte der Erde ringsum an, sonst stünde das Becken als dunkles Rechteck darin.
// Rand = kleinstes und größtes x, kleinstes und größtes y des Beckens (cm), RandAn = 0 im Zimmer
float innen = min(P.z, lerp(99.0, abs(nf.x) > 0.5 ? min(P.y - Rand.z, Rand.w - P.y) : min(P.x - Rand.x, Rand.y - P.x), flach));
W.x = lerp(W.x, 0.45, RandAn * smoothstep(0.03, 0.01, abs(nf.z)) * smoothstep(3.5, 0.3, innen));
#endif
float3 an = abs(n);
#if PIXELSHADER && !RAYHITGROUPSHADER
// Steht eine Projektion fast quer zur echten Fläche (Kante zwischen Scheibe und Schacht, steile Stufen), zöge sich das
// Foto dort in dünne Streifen: solche Projektionen weglassen, die übrigen teilen sich das Gewicht
float3 ng = cross(ddx(P), ddy(P));
ng = abs(ng) / max(length(ng), 1e-9);
an = max(an, 0.05) * smoothstep(0.50, 0.74, ng);
an /= max(max(an.x, an.y), max(an.z, 1e-5));  // sonst bleibt nach der Potenz nichts übrig: schwarze Splitter
#endif
float3 w = pow(an, Sharp); w /= max(w.x + w.y + w.z, 1e-5);
#if PIXELSHADER && !RAYHITGROUPSHADER
#endif
float3 pd = P / DetailTile;
float micro = 0.0;
float3 pdx = 0.0, pdy = 0.0;
#if PIXELSHADER && !RAYHITGROUPSHADER
pdx = ddx(pd); pdy = ddy(pd);
float tpp = length(fwidth(pd)) * 2048.0 * MicroScale;
micro = saturate(1.6 - tpp * 0.18) * MicroStrength;
#endif

// Gegen das Kachelmuster: Weiche Wolken teilen die Erde in Gebiete, jedes zeigt eine andere Stelle des Fotos; an den
// Grenzen wird kurz übergeblendet. Gelesen wird nur, was Gewicht hat (auf der Scheibe meist eine Richtung, ein Gebiet).
float3 wp = P * Wechsel + 57.3, wi = floor(wp), wf = wp - wi;
wf = wf * wf * (3.0 - 2.0 * wf);
float wolke = 0.0;
for (int e = 0; e < 8; e++)
{
	float3 ec = float3(e & 1, (e >> 1) & 1, (e >> 2) & 1), h = frac((wi + ec) * float3(0.1031, 0.1030, 0.0973));
	h += dot(h, h.yzx + 33.33);
	float3 g = lerp(1.0 - wf, wf, ec);
	wolke += frac((h.x + h.y) * h.z) * g.x * g.y * g.z;
}
wolke *= 9.0;
// Ganz nah liegen zwei Reliefs übereinander: beide schwächer, sonst kippen die Hänge der Körnchen ganz aus dem flachen
// Lampenlicht und der Boden zerfällt in schwarze Streifen
float relief = NormalStrength * lerp(0.80, 0.58, micro), reliefFein = 0.62 * micro;
float gebiet = floor(wolke), blende = smoothstep(0.38, 0.62, wolke - gebiet);

float2 mo = float2(0.31, 0.83);
float3 detail = 0.0, arm = 0.0;
float microLum = 0.0;
// Relief: Normal-Map (OpenGL, Grün = Bild oben). Das Foto liegt senkrecht zur Fläche; je flacher der Blick sie streift, desto mehr
// dreht es sich zur Kamera, sonst schrumpfen die Körner zu Strichen und die Erde sieht aus wie gekämmtes Fell (PC-Runden 23
// bis 26 und Lauf 4: 13 feste Richtungen waren an Steilwänden zu grob). Damit nichts mitschwimmt, gelten nur feste Richtungen,
// ein Raster von rund 14 Grad auf dem Würfel; gelesen werden die vier nächsten, meist zählen eine oder zwei
float nv = abs(dot(Blick, n));
#if PIXELSHADER && !RAYHITGROUPSHADER
nv = min(nv, abs(dot(Blick, normalize(cross(ddx(P), ddy(P)) + float3(0.0, 0.0, 1e-9)))));  // an steilen Stufen weicht das Netz weit von n ab
#endif
float3 rz = normalize(lerp(n, Blick, smoothstep(0.97, 0.76, nv))), ra = abs(rz);
float3 rAchse = ra.z >= max(ra.x, ra.y) ? float3(0.0, 0.0, 1.0) : ra.y >= ra.x ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
float3 rq = rz * (4.0 / max(ra.x, max(ra.y, ra.z))), rE = rAchse.zxy, rF = rAchse.yzx;
float2 rp = float2(dot(rq, rE), dot(rq, rF)), rl = floor(rp), rg = rp - rl;
float rSumme = 0.0, rBest = max(rg.x, 1.0 - rg.x) * max(rg.y, 1.0 - rg.y);
float3 hang = float3(0.0, 0.0, 0.0);
for (int r2 = 0; r2 < 4; r2++)
{
	float2 ro = float2(r2 & 1, r2 >> 1), rh = lerp(1.0 - rg, rg, ro);
	float3 rk = rAchse * dot(rq, rAchse) + rE * (rl.x + ro.x) + rF * (rl.y + ro.y), rd = normalize(rk);
	float wa = rh.x * rh.y / rBest;
	wa *= wa * wa; wa *= wa;                // knappe Übergänge, sonst liegen zwei Fotos durchscheinend übereinander
	wa *= wa;
	if (wa <= 0.004) continue;
	rSumme += wa;
	float3 rt = normalize(abs(rd.z) > 0.9 ? float3(0.0, 1.0, 0.0) : float3(-rd.y, rd.x, 0.0)), rb = cross(rd, rt);
	float2 uv = float2(dot(pd, rt), dot(pd, rb)) + frac(dot(floor(rk + 0.5), float3(0.371, 0.713, 0.547))), dx = float2(dot(pdx, rt), dot(pdx, rb)), dy = float2(dot(pdy, rt), dot(pdy, rb));
	for (int v = 0; v < 2; v++)
	{
		float g = v == 0 ? 1.0 - blende : blende;
		BRANCH if (wa * g > 0.004)
		{
			// Jedes Gebiet dreht das Foto auch: Seine Furchen liegen sonst überall waagrecht und senkrecht und sehen von weitem
			// wie Gewebe aus. Das Relief dreht sich mit zurück
			float2 z = frac(sin((gebiet + v) * float2(12.9898, 78.233)) * 43758.5453), q;
			sincos((z.x + z.y * 7.0) * 6.2831853, q.x, q.y);
			float2 u = float2(q.y * uv.x - q.x * uv.y, q.x * uv.x + q.y * uv.y) + z;
			float2 gx = float2(q.y * dx.x - q.x * dx.y, q.x * dx.x + q.y * dx.y), gy = float2(q.y * dy.x - q.x * dy.y, q.x * dy.x + q.y * dy.y);
			detail += BTG(DetA, u, gx, gy).rgb * wa * g;
			arm += BTG(DetARM, u, gx, gy).rgb * wa * g;
			float2 b = (BTG(DetN, u, gx, gy).xy * 2.0 - 1.0) * relief;
			BRANCH if (micro > 0.0)
			{
				float2 um = u * MicroScale + mo;
				microLum += dot(BTG(FeinA, um, gx * MicroScale, gy * MicroScale).rgb, float3(0.3, 0.5, 0.2)) / 0.25 * wa * g;
				b += (BTG(FeinN, um, gx * MicroScale, gy * MicroScale).xy * 2.0 - 1.0) * reliefFein;
			}
			b.y = -b.y;   // Bild oben ist -v
			hang += (rt * (q.y * b.x + q.x * b.y) + rb * (q.y * b.y - q.x * b.x)) * wa * g;
		}
	}
}
rSumme = max(rSumme, 1e-4);
detail /= rSumme; arm /= rSumme; microLum /= rSumme; hang /= rSumme;
detail *= lerp(1.0, microLum, 0.75 * micro);
// Einzelne helle Quarzkörnchen, wie sie in jeder Erde glitzern
float quarz = smoothstep(1.9, 2.6, microLum) * micro;
float3 nb = normalize(n + hang);

float kPixel = 1.0;
#if PIXELSHADER && !RAYHITGROUPSHADER
kPixel = length(fwidth(P));
#endif
//KOERNCHEN
// Gerechnete Körnchen sind im Raum fest und schrumpfen an gestreiften Flächen zu Strichen; das Foto (6 µm je Bildpunkt) ist bis
// dicht heran scharf und sieht echter aus. Sie zählen darum nur auf Ameisenhöhe und dort, wo man die Fläche von vorn sieht
float kAn = smoothstep(0.55, 0.85, nv) * smoothstep(0.0024, 0.0010, kPixel);
kHang *= kAn; kFarbe = lerp(0.92, kFarbe, kAn); kSpalt = lerp(1.0, kSpalt, kAn);
// Erde am Glas: Die Fläche ist dort ganz eben und senkrecht (auch am runden Glas). Was die Scheibe berührt, ist flach
// gedrückt und etwas dunkler, Vertiefungen dazwischen liegen im Schatten.
float glas = 0.0, beruehrt = 0.0, platt = 0.0;
#if PIXELSHADER && !RAYHITGROUPSHADER
glas = smoothstep(0.03, 0.008, abs(n.z)) * smoothstep(0.45, 0.20, length(fwidth(n)) / max(length(fwidth(P)), 1e-6));
glas = max(glas, saturate(-W.y) * smoothstep(0.65, 0.35, abs(n.z)));  // Erdabbruch der Landschaft (UV y = -1): gleiche Farbe
// In der Natur steht dort keine Scheibe, nichts ist angedrückt: Die Erde draußen war sonst dunkler als die in der Grube, mit Naht
platt = glas * lerp(1.0, 0.25, RandAn);
beruehrt = platt * smoothstep(0.35, 0.75, arm.r * dot(detail, float3(1.3, 1.3, 1.3)));
kHang *= 1.0 - 0.75 * beruehrt;
nb = normalize(lerp(nb, n, 0.55 * beruehrt));
#endif
nb = normalize(nb + 0.75 * kHang);
// Angedrückte Erde ist kein Kork: hellere und dunklere Schollen und dazwischen flache Luftspalte, in die kein Licht fällt
BRANCH if (glas > 0.01)
{
	float2 stufe = 0.0;
	float3 hoehe = float3(0.0, 0.0, 0.0);
	for (int o = 0; o < 2; o++)
	{
		float3 lp = P * (o == 0 ? float3(0.7, 0.7, 1.1) : float3(5.3, 5.3, 8.3)) + 31.7 * (o + 1), li = floor(lp), lf = lp - li, lr = lf;
		lf = lf * lf * (3.0 - 2.0 * lf);
		float s = 0.0;
		for (int e = 0; e < 8; e++)
		{
			float3 ec = float3(e & 1, (e >> 1) & 1, (e >> 2) & 1), h = frac((li + ec) * float3(0.1031, 0.1030, 0.0973));
			h += dot(h, h.yzx + 33.33);
			float3 g = lerp(1.0 - lf, lf, ec);
			float hw = frac((h.x + h.y) * h.z);
			s += hw * g.x * g.y * g.z;
			float3 gd = 6.0 * lr * (1.0 - lr) * (2.0 * ec - 1.0);
			hoehe += hw * float3(gd.x * g.y * g.z, g.x * gd.y * g.z, g.x * g.y * gd.z) * (o == 0 ? 0.55 : 0.40);
		}
		if (o == 0) stufe.x = s; else stufe.y = s;
	}
	float luft = glas * smoothstep(0.66, 0.80, 0.5 * stufe.x + 0.5 * stufe.y);
	nb = normalize(nb - RandAn * glas * (hoehe - n * dot(hoehe, n)));   // Dellen und Grate einer gegrabenen Wand
	detail *= lerp(1.0, 0.70 + 0.60 * stufe.x, glas) * (1.0 - 0.45 * luft);
	arm.r *= 1.0 - 0.5 * luft;
}
detail *= kFarbe * lerp(1.0, lerp(lerp(0.62, 0.82, smoothstep(0.006, 0.030, kPixel)), 0.94, beruehrt), platt);
arm.r *= (0.5 + 0.5 * kSpalt) * lerp(1.0, lerp(0.7, 1.0, beruehrt), platt);

// Farbe: dunkle Terrarienerde. Unten lehmbraun (Gänge und Ameisen bleiben gut sichtbar), oben eine dunkle, humose
// Schicht mit unregelmäßiger Grenze; Aushub (lose Krümel) kommt von unten und ist deshalb heller. Das Sandfoto liefert
// nur noch die großflächigen Flecken, die Körner Struktur und feine Farbunterschiede.
const float3 LumW = float3(0.3, 0.5, 0.2);
float3 pm = P / MacroTile;
float blotch = dot(BTS(Mac, pm.yz).rgb * w.x + BTS(Mac, pm.xz).rgb * w.y + BTS(Mac, pm.xy).rgb * w.z, LumW);
blotch = smoothstep(0.15, 0.25, blotch);
// Grenze der Humusschicht: großflächig und auch in der Höhe verschieden, sonst entstehen an der Scheibe Streifen
float3 pe = P / 61.0 + 0.37;
float edge = dot(BTS(Mac, pe.yz).rgb * w.x + BTS(Mac, pe.xz).rgb * w.y + BTS(Mac, pe.xy).rgb * w.z, LumW);
edge = smoothstep(0.16, 0.24, edge);
// Von weitem bleiben von den Krümeln sonst nur gleichmäßig verteilte dunkle Tupfen übrig, wie bei einer Korkplatte
float fern = smoothstep(0.006, 0.030, kPixel);
float3 grainRel = detail / max(DetailMean, 1e-3);
float grainLum = dot(grainRel, float3(0.3, 0.5, 0.2));
grainRel = lerp(grainLum.xxx, grainRel, GrainColor) * pow(max(grainLum, 0.05), lerp(0.55, 0.25, fern));
// Nestöffnung in der Natur: Die Grube zeigt dieselbe Bodenaufnahme wie die Erdwand ringsum (M_Erdwand), Steine und Schichten
// laufen darin weiter. Grube = Seite des Schnitts (-1 = zu), KanteA und KanteB = Oberkante der Erde an acht Stellen der Wand.
// Ort in der Aufnahme: längs der Wand und unter der Kante, an Schrägen um die Tiefe versetzt, damit sich nichts zieht.
float gm = 0.0, gKorn2 = 1.0;
float3 gFarbe = float3(0.0, 0.0, 0.0), hangW = float3(0.0, 0.0, 0.0);
#if PIXELSHADER && !RAYHITGROUPSHADER
float gNah = smoothstep(0.024, 0.010, min(length(ddx(P)), length(ddy(P))));
// Wo der Blick die Fläche nur streift, drängen sich die Körner zu Strichen wie Fell: dort treten sie zurück
float gStreif = smoothstep(0.10, 0.42, abs(dot(normalize(cross(ddx(P), ddy(P))), Blick)));
BRANCH if (Grube >= 0.0 && RandAn > 0.5)
{
	bool gQuer = Grube < 0.5 || (Grube > 1.5 && Grube < 2.5);
	float gLang = gQuer ? Rand.w - Rand.z : Rand.y - Rand.x;
	float gx = Grube < 0.5 ? P.y - Rand.z : Grube < 1.5 ? Rand.y - P.x : Grube < 2.5 ? Rand.w - P.y : P.x - Rand.x;
	float gd = Grube < 0.5 ? P.x - Rand.x : Grube < 1.5 ? P.y - Rand.z : Grube < 2.5 ? Rand.y - P.x : Rand.w - P.y;
	float3 gu = gQuer ? float3(0.0, Grube < 0.5 ? 1.0 : -1.0, 0.0) : float3(Grube < 1.5 ? -1.0 : 1.0, 0.0, 0.0);
	float gk = clamp(gx / gLang, 0.0, 1.0) * 7.0, kante = 0.0;
	for (int k1 = 0; k1 < 8; k1++) kante += (k1 < 4 ? dot(KanteA, float4(k1 == 0, k1 == 1, k1 == 2, k1 == 3)) : dot(KanteB, float4(k1 == 4, k1 == 5, k1 == 6, k1 == 7))) * saturate(1.0 - abs(gk - float(k1)));
	float gt = kante - P.z;
	gm = smoothstep(0.15, 0.7, gt) * step(-0.3, gd);
	// Im Rahmen der Wand gerechnet: x läuft daran entlang, y in die Erde hinein, z nach unten. Wie oben feste Richtungen, hier alle 18 Grad
	float3 gHin = gQuer ? float3(Grube < 0.5 ? 1.0 : -1.0, 0.0, 0.0) : float3(0.0, Grube < 1.5 ? 1.0 : -1.0, 0.0);
	bool gSpiegel = Grube > 0.5 && Grube < 2.5;           // links und hinten läuft das Bild andersherum (BildOrt in Erdwand.cpp)
	if (gSpiegel) { gx = -gx; gu = -gu; }
	float3 gp = float3(gx + (Grube < 0.5 ? 51.0 : Grube < 1.5 ? 51.0 : Grube < 2.5 ? 39.0 : 7.0), gd, gt), gz = float3(dot(rz, gu), dot(rz, gHin), -rz.z), gpx = ddx(gp), gpy = ddy(gp);
	float3 ga3 = abs(gz), gAchse = ga3.y >= max(ga3.x, ga3.z) ? float3(0.0, 1.0, 0.0) : ga3.z >= ga3.x ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0);
	float3 gq = gz * (3.0 / max(ga3.x, max(ga3.y, ga3.z))), gE = gAchse.zxy, gF = gAchse.yzx;
	float2 gs = float2(dot(gq, gE), dot(gq, gF)), gl0 = floor(gs), gg = gs - gl0;
	float gBest = max(gg.x, 1.0 - gg.x) * max(gg.y, 1.0 - gg.y), gSumme = 0.0;
	for (int g2 = 0; g2 < 4; g2++)
	{
		float2 go = float2(g2 & 1, g2 >> 1), gw2 = lerp(1.0 - gg, gg, go);
		float3 rd = normalize(gAchse * dot(gq, gAchse) + gE * (gl0.x + go.x) + gF * (gl0.y + go.y));
		float ga = gw2.x * gw2.y / gBest;
		ga *= ga;
		if (ga <= 0.01) continue;
		gSumme += ga;
		float3 rt = abs(rd.z) > 0.9 ? float3(1.0, 0.0, 0.0) : normalize(float3(rd.y, -rd.x, 0.0) * (rd.y < -0.01 ? -1.0 : 1.0)), rb = cross(rd, rt);
		rb *= rb.z < -0.01 || (abs(rb.z) <= 0.01 && rb.y < 0.0) ? -1.0 : 1.0;
		float2 gv = float2(dot(gp, rt), dot(gp, rb)) / float2(64.0, 48.0), gdx = float2(dot(gpx, rt), dot(gpx, rb)) / float2(64.0, 48.0), gdy = float2(dot(gpy, rt), dot(gpy, rb)) / float2(64.0, 48.0);
		// Aus der Nähe ist die Aufnahme sechsfach vergrößert und nur noch ein verwaschenes Tarnmuster (PC-Runde 25): Dort gibt sie
		// bloß den Ton der Stelle vor (3 bis 6 mm weich), die Körner kommen aus dem Erdfoto für die Nahsicht
		float3 gFern = BTG(WandA, gv, gdx, gdy).rgb;
		BRANCH if (gNah > 0.01) gFern = lerp(gFern, BTG(WandA, gv, float2(0.55 / 64.0, 0.0), float2(0.0, 0.55 / 48.0)).rgb, gNah);
		gFarbe += gFern * ga;
		float2 gr = BTG(WandN, gv, gdx, gdy).xy * 2.0 - 1.0;   // Grün = Bild unten (beim Import gewendet)
		float3 gh = rt * gr.x + rb * gr.y;
		hangW += (gu * gh.x + gHin * gh.y + float3(0.0, 0.0, -gh.z)) * ga;
	}
	gFarbe /= max(gSumme, 1e-4); hangW /= max(gSumme, 1e-4);
	nb = normalize(nb + lerp(1.1, 0.25, gNah) * gm * hangW);
	float gHell = dot(gFarbe, LumW);
	gFarbe *= lerp(1.0, clamp(lerp(0.13, gHell, 0.45) / max(gHell, 0.01), 0.5, 2.0), gNah);
	float gKorn = lerp(1.0, clamp(grainLum, 0.45, 1.7), 0.55 * (1.0 - fern));
	gFarbe *= lerp(float3(gKorn, gKorn, gKorn), lerp(float3(1.0, 1.0, 1.0), clamp(grainRel, 0.25, 2.2), 0.35 + 0.65 * gStreif), gNah) * kFarbe;
	gFarbe *= lerp(float3(1.0, 1.0, 1.0), float3(0.90, 0.94, 1.02), gNah);
}
float gKrume = kAn * gNah * gStreif * step(0.5, RandAn) * lerp(0.75, 1.0, gm);
// Gebrochene Erde besteht aus Krümeln von 0,3 bis 2 mm: zwei Lagen, aus der Nähe gerechnet, mit Schattenfuge ringsum
BRANCH if (gKrume > 0.01)
{
	for (int gl = 0; gl < 2; gl++)
	{
		float3 kq2 = P * (gl == 0 ? 5.5 : 14.0) + 77.0 + 0.30 * float3(sin(P.y * 7.1 + P.z * 2.3), sin(P.z * 6.7 + P.x * 3.1), sin(P.x * 7.9 + P.y * 2.9)) + 0.10 * (hang + kHang), ki2 = floor(kq2), kf2 = kq2 - ki2, zu = float3(0.0, 0.0, 0.0);
		float best = 0.0, rand2 = 9.0, ton = 0.5;
		for (int k3 = 0; k3 < 27; k3++)
		{
			float3 ko = float3(k3 % 3 - 1, (k3 / 3) % 3 - 1, k3 / 9 - 1), kh = frac((ki2 + ko) * float3(0.1031, 0.1030, 0.0973));
			kh += dot(kh, kh.yxz + 33.33);
			kh = frac((kh.xxy + kh.yxx) * kh.zyx);
			float gross = frac(kh.x * 17.3 + kh.z * 5.1);
			gross = 0.16 + 0.62 * gross * gross;
			float3 kr = (ko + 0.1 + 0.8 * kh - kf2) * (0.70 + 0.65 * kh.zxy);
			float kl = lerp(length(kr), 0.72 * (abs(kr.x + 0.4 * kr.y) + abs(kr.y - 0.4 * kr.z) + abs(kr.z + 0.4 * kr.x)), 0.25 + 0.6 * kh.x) / gross;
			rand2 = min(rand2, kl);
			if (1.0 - kl > best) { best = 1.0 - kl; zu = kr / gross; ton = kh.y; }
		}
		float da = smoothstep(0.0, 0.22, best);
		float3 hin = -zu * da;
		hin -= n * dot(hin, n);
		nb = normalize(nb + (gl == 0 ? 0.75 : 0.60) * gKrume * hin);
		gKorn2 *= lerp(1.0, lerp(lerp(0.45, 0.90, smoothstep(1.0, 1.7, rand2)), lerp(0.80, 1.18, ton), da), gKrume * (gl == 0 ? 0.8 : 0.7));
	}
}
#endif
float3 deep = lerp(float3(0.098, 0.076, 0.057), float3(0.140, 0.112, 0.086), blotch);
float3 humus = lerp(float3(0.042, 0.032, 0.024), float3(0.080, 0.060, 0.045), blotch);
float top = smoothstep(-2.8, -1.3, P.z - Oben + (edge - 0.5) * 1.4) * (1.0 - 0.75 * saturate(W.y));
// Gewachsene Schichten: Humus zieht in Zungen nach unten, darunter ockerfarbener Lehm, eine unterbrochene Linse aus hellem
// Sand, unten feuchter und dunkler. Flecken und Grenzen kommen aus dem Sandfoto, waagrecht gestreckt.
// Längs der Wand gemessen: x + y ist auf einer Wand schräg nach (1, 1) überall gleich, das gab dort Streifen wie Holzmaserung.
// Solche Wände nehmen x - y, dazwischen (rundes Glas) wird übergeblendet
float quer = smoothstep(0.10, 0.34, n.x * n.y);
float2 sp = float2(P.x + P.y, P.z), sr2 = float2(P.x - P.y + 13.0, P.z);
float2 sdx = 0.0, sdy = 0.0;
#if PIXELSHADER && !RAYHITGROUPSHADER
sdx = ddx(sr2); sdy = ddy(sr2);
#endif
float unter = Oben - P.z;
float weit = smoothstep(0.14, 0.26, dot(BTS(Mac, sp / float2(47.0, 21.0) + float2(0.21, 0.64)).rgb, LumW));
float eng = smoothstep(0.14, 0.26, dot(BTS(Mac, sp / float2(15.0, 8.5) + float2(0.63, 0.12)).rgb, LumW));
BRANCH if (quer > 0.004)
{
	weit = lerp(weit, smoothstep(0.14, 0.26, dot(BTG(Mac, sr2 / float2(47.0, 21.0) + float2(0.21, 0.64), sdx / float2(47.0, 21.0), sdy / float2(47.0, 21.0)).rgb, LumW)), quer);
	eng = lerp(eng, smoothstep(0.14, 0.26, dot(BTG(Mac, sr2 / float2(15.0, 8.5) + float2(0.63, 0.12), sdx / float2(15.0, 8.5), sdy / float2(15.0, 8.5)).rgb, LumW)), quer);
}
deep *= lerp(float3(0.78, 0.76, 0.75), float3(1.24, 1.17, 1.04), weit) * lerp(0.86, 1.12, eng);
float linse = abs(unter - 7.2 - 4.5 * (weit - 0.5) - 1.2 * (eng - 0.5)) / (0.25 + 0.75 * eng);
linse = smoothstep(1.0, 0.55, linse) * smoothstep(0.30, 0.55, eng);
deep = lerp(deep, float3(0.200, 0.168, 0.130), 0.65 * linse);
deep *= lerp(1.0, 0.62, smoothstep(10.0, 19.0, unter + 7.0 * (weit - 0.5)));
top = saturate(top + 0.55 * smoothstep(9.0, 1.5, unter) * smoothstep(0.62, 0.30, eng) * (1.0 - 0.75 * saturate(W.y)));
// Oberste 1 bis 2 cm an der Schnittfläche: fast schwarzer Wurzelfilz unter der Grasnarbe, darin helle feine Wurzeln
float filz = smoothstep(2.3, 0.9, unter + 2.2 * (weit - 0.5) + 1.1 * (eng - 0.5)) * smoothstep(0.65, 0.35, abs(n.z));
top = max(top, filz);
humus *= lerp(1.0, 0.62, filz);
float fl = quer > 0.5 ? sr2.x : sp.x;
float2 fq = float2(fl * 2.6 + 1.1 * sin(P.z * 1.7 + 0.9 * fl) + 0.35 * sin(P.z * 5.3), P.z * 0.55);
float fa = abs(frac(fq.x) - 0.5) / (0.014 + 0.8 * fwidth(fq.x));
float faser = saturate(1.3 - fa) * step(0.72, frac(sin(floor(fq.x) * 12.99 + 3.0 * floor(fq.y)) * 4375.85)) * smoothstep(3.6, 0.8, unter + 1.6 * (eng - 0.5));
humus = lerp(humus, float3(0.150, 0.108, 0.066), 0.40 * faser * smoothstep(0.65, 0.35, abs(n.z)) * (1.0 - fern));
float3 albedo = lerp(deep, humus, top) * grainRel * Hell;
// Steinchen in der Erde: in jeder dritten Zelle eines, 1 bis 6 mm, schräg liegend und verbeult. Nur an Schnittflächen.
float steil = smoothstep(0.65, 0.35, abs(n.z)) * (1.0 - gm);
BRANCH if (steil > 0.0)
{
	float3 sq = P / 1.05 + 91.0, si = floor(sq), sf = sq - si, sh = frac(si * float3(0.1031, 0.1030, 0.0973));
	sh += dot(sh, sh.yxz + 33.33);
	sh = frac((sh.xxy + sh.yxx) * sh.zyx);
	float sGross = frac(sh.x * 13.7 + sh.y * 7.3), sTon = frac(sh.z * 19.1 + sh.x * 3.7);
	sGross = sGross > 0.62 ? 0.03 + 0.26 * pow((sGross - 0.62) / 0.38, 3.0) : 0.0;   // viele kleine, wenige große
	float3 sr = sf - (0.32 + 0.36 * sh);
	sr.z += 0.5 * (sh.y - 0.5) * (sr.x + sr.y);
	sr *= float3(0.85, 0.85, 1.05 + 0.9 * sh.x);
	sr += 0.028 * sin(sr.yzx * 21.0 + sh * 40.0) + 0.011 * sin(sr.zxy * 53.0 + sh * 90.0);
	float sl = lerp(length(sr), 0.75 * (abs(sr.x + 0.3 * sr.z) + abs(sr.y - 0.3 * sr.x) + abs(sr.z)), 0.22) + 0.012 * (grainLum - 1.0);
	float sw = max(kPixel / 1.05, 0.006), sDrin = smoothstep(sGross + sw, sGross - sw, sl) * step(0.01, sGross) * steil;
	float sRand = smoothstep(sGross + 0.05, sGross, sl) * step(0.01, sGross) * steil * (1.0 - sDrin);
	float3 sFarbe = lerp(lerp(float3(0.110, 0.098, 0.082), float3(0.215, 0.172, 0.120), sTon), float3(0.245, 0.215, 0.170), smoothstep(0.80, 0.95, sTon));
	// Er steckt in der Erde: gewölbt, am Rand und in Flecken von Erde bedeckt, ringsum eine Schattenfuge
	float sTief = saturate(sl / max(sGross, 1e-3)), sErde = saturate(0.30 + 0.9 * (grainLum - 0.9) + 0.75 * smoothstep(0.62, 0.98, sTief));
	albedo = lerp(albedo, lerp(sFarbe * 0.72 * lerp(0.8, 1.2, eng) * lerp(1.0, grainLum, 0.35) * Hell, albedo, sErde), 0.95 * sDrin) * (1.0 - 0.60 * sRand);
	float3 sKugel = sr / max(length(sr), 1e-3);
	sKugel = normalize(n + 0.9 * sTief * sTief * (sKugel - n * dot(sKugel, n)));
	nb = normalize(lerp(nb, sKugel, 0.75 * sDrin));
}
albedo = lerp(albedo, gFarbe * Hell, gm) * gKorn2;
albedo = lerp(albedo, float3(0.40, 0.34, 0.26), quarz * 0.7 * (1.0 - 0.7 * gm));

// Feuchte und lose Krümel aus UV 0 (aus der Simulation)
float moist = saturate(W.x);
float loose = saturate(W.y);
// In der Grube dunkelt nur die feuchte Haut der Räume: Die Erdwand daneben kennt keine Feuchte, sonst stünde dort ein grauer Fleck
float wet = lerp(smoothstep(0.1, 0.9, moist), smoothstep(0.45, 0.8, moist), gm);
albedo *= lerp(1.0, WetDarken, wet);
// Kammern und Gänge in der Grube: dunkler, satter Lehm. Ohne Decke darüber sahen sie aus wie helle Steine (PC-Runde 26)
// Der Boden bleibt heller als Wände und Decke: So bekommt die Kammer Tiefe, und die dunklen Tiere heben sich ab (PC-Lauf 4)
albedo *= lerp(float3(1.0, 1.0, 1.0), lerp(float3(0.52, 0.49, 0.45), float3(0.92, 0.88, 0.82), smoothstep(0.35, 0.85, n.z)), gm * smoothstep(0.50, 0.70, moist));
albedo = lerp(albedo, albedo * albedo / max(dot(albedo, float3(0.33, 0.33, 0.34)), 1e-3) * 0.9, wet * 0.10);
albedo *= lerp(1.0, 1.08, loose * (1.0 - wet));

float occlusion = lerp(1.0, arm.r, AOStrength) * lerp(1.0, 0.85, loose);
// Unter der Erde kaum Glanz: Nasse Kanten spiegelten dort den Himmel und standen als grauweiße Streifen im Gang (PC-Runde 26)
float smoothness = saturate((1.0 - arm.g) * 0.5 + WetSmooth * wet * wet * (1.0 - 0.8 * gm) * lerp(1.0, 0.15, smoothstep(0.3, 1.2, Oben - P.z)) + 0.45 * quarz * (1.0 - 0.7 * gm));

NormalWS = nb;
Rough = saturate(1.0 - smoothness);
AO = occlusion;
// Poröse Erde spiegelt auch im streifenden Blick nicht: Mit festen 0,25 lag auf den Stufen am Loch ein glatter grauer Schleier
// aus Himmelslicht (PC-Lauf 5, B0_oben). Unter 0,25 nimmt Unreal den Randglanz mit zurück. Nasse Erde und Quarz glänzen weiter.
Glanz = lerp(0.06, 0.25, saturate(smoothstep(0.55, 0.9, wet) + quarz));
#undef BTS
#undef BTG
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


def sand_rand(m):
    """Grenzen des Beckens (cm) als vier Zahlen, gesetzt von AAntTerrarium::ApplySurroundings."""
    return vier(m, "Rand", 1100, (-1000.0, 1000.0, -1000.0, 1000.0))


def vier(m, name, y, start=(0.0, 0.0, 0.0, 0.0)):
    """Parameter aus vier Zahlen."""
    v = expr(m, unreal.MaterialExpressionVectorParameter, -1100, y)
    v.set_editor_property("parameter_name", name)
    v.set_editor_property("default_value", unreal.LinearColor(*start))
    a = expr(m, unreal.MaterialExpressionAppendVector, -900, y)
    MEL.connect_material_expressions(v, "", a, "A")
    MEL.connect_material_expressions(v, "A", a, "B")
    return a


def sand_material(tex):
    """Wie im Bildtest (der Sand dort hat dem Nutzer gefallen). UV 0 = (Feuchte, lose Krümel) aus der Simulation."""
    m = new_material("M_Sand")
    m.set_editor_property("tangent_space_normal", False)
    # Sicherheitsnetz: falls die Dreiecke im Spiel andersherum umlaufen, bleibt der Sand trotzdem sichtbar
    m.set_editor_property("two_sided", True)
    setp(m, "used_with_instanced_static_meshes", True)  # auch für herumgetragene Körner nutzbar
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    import importlib
    import ae_deko
    importlib.reload(ae_deko)
    cu.set_editor_property("code", SAND_HLSL.replace("//KOERNCHEN", ae_deko.KOERNCHEN_HLSL))
    cu.set_editor_property("description", "Sand triplanar (wie Unity AntSim/Sand)")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [custom_input(n) for n in ["P", "N", "W", "DetA", "DetN", "DetARM", "Mac", "Hell", "FeinA", "FeinN", "Oben", "Rand", "RandAn", "WandA", "WandN", "Blick", "Grube", "KanteA", "KanteB"]])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    cu.set_editor_property("additional_outputs", [custom_output("NormalWS", F3), custom_output("Rough", F1), custom_output("AO", F1), custom_output("Glanz", F1)])
    # Mesh-Koordinaten (cm): der Terrarium-Actor steht unverschoben im Ursprung
    wp = expr(m, unreal.MaterialExpressionLocalPosition, -800, -200)
    vn = expr(m, unreal.MaterialExpressionVertexNormalWS, -800, -100)
    uv = expr(m, unreal.MaterialExpressionTextureCoordinate, -800, 0)
    S = unreal.MaterialSamplerType
    tA = tex_object(m, tex["detA"], S.SAMPLERTYPE_COLOR, -800, 100, "Koerner_Farbe")
    tN = tex_object(m, tex["detN"], S.SAMPLERTYPE_LINEAR_COLOR, -800, 250, "Koerner_Relief")
    tR = tex_object(m, tex["detARM"], S.SAMPLERTYPE_MASKS, -800, 400, "Koerner_AO_Rauheit")
    tM = tex_object(m, tex["mac"], S.SAMPLERTYPE_COLOR, -800, 550, "Sandfarbe")
    tF = tex_object(m, tex["feinA"], S.SAMPLERTYPE_COLOR, -800, 800, "Fein_Farbe")
    tG = tex_object(m, tex["feinN"], S.SAMPLERTYPE_LINEAR_COLOR, -800, 950, "Fein_Relief")
    rand = sand_rand(m)
    hell = scalar_param(m, "Helligkeit", 1.0, -800, 700)  # ganze Erde heller/dunkler, ohne neu zu bauen
    for src, name in ((hell, "Hell"), (wp, "P"), (vn, "N"), (uv, "W"), (tA, "DetA"), (tN, "DetN"), (tR, "DetARM"), (tM, "Mac"), (tF, "FeinA"), (tG, "FeinN"),
                      (const1(m, SOIL, -1300, 900), "Oben"), (rand, "Rand"), (scalar_param(m, "RandAn", 0.0, -800, 1250), "RandAn"),
                      (tex_object(m, tex["wandA"], S.SAMPLERTYPE_COLOR, -800, 1350, "Wand_Farbe"), "WandA"), (tex_object(m, tex["wandN"], S.SAMPLERTYPE_NORMAL, -800, 1500, "Wand_Relief"), "WandN"),
                      (expr(m, unreal.MaterialExpressionCameraVectorWS, -800, 1600), "Blick"), (scalar_param(m, "Grube", -1.0, -800, 1650), "Grube"), (vier(m, "KanteA", 1750), "KanteA"), (vier(m, "KanteB", 1900), "KanteB")):  # Oberkante der Erde in cm: darunter liegt die Humusschicht
        if not MEL.connect_material_expressions(src, "", cu, name):
            warn("Sand: Eingang %s nicht verbunden" % name)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(cu, "Glanz", unreal.MaterialProperty.MP_SPECULAR)
    return finish(m)


ERDWAND_HLSL = r"""
// Erdwand (Deko/Erdwand.h): Bodenprofil aus Foto-Scans, 64 x 48 cm. Gerade von vorn aufgelegt zöge sich das Bild an jeder Kante und in
// jedem Loch zu Schlieren. Darum läuft es dort um die Ecke weiter: Steht (Überstand in cm) kommt an der Seite zur Bildstelle dazu,
// oben und unten an einem Brocken ebenso. Hang = Steigung nach rechts und nach unten im Bild, T = Bildrichtung rechts.
// Ganz nah liegen darüber dieselben Krümelfotos wie auf der Erde im Becken, dreiseitig in Weltmaßen (5 cm und 1,144 cm groß, beide
// farblos mit mittlerer Helligkeit 0,245).
float3 A = normalize(float3(N.xy, 1e-4)), R = normalize(float3(T.xy, 0.0)), U = float3(0.0, 0.0, -1.0);
float3 n = normalize(A - R * Hang1.x - U * Hang1.y);
float3 g3 = abs(float3(dot(n, A), dot(n, R), n.z)); g3 *= g3; g3 = g3 * g3;       // vorn, seitlich, oben und unten
g3 = max(g3 / (g3.x + g3.y + g3.z) - 0.04, 0.0); g3 /= g3.x + g3.y + g3.z;
float2 kx = float2(sign(Hang1.x) * Steht / 64.0, 0.0), ky = float2(0.0, sign(Hang1.y) * Steht / 48.0);
float3 c = Farbe * g3.x, fug = float3(Arh.rg, 0.0) * g3.x, mikro = float3(0.0, 0.0, 0.0);
#if PIXELSHADER && !RAYHITGROUPSHADER
float2 ux = ddx(UV), uy = ddy(UV), hs = float2(ddx(Steht), ddy(Steht));
#define SEITE(gew, k, X, Y) \
	BRANCH if (gew > 0.0) \
	{ \
		float2 uv2 = float2(UV.x + k.x, abs(UV.y + k.y)), rs = sign(k) / float2(64.0, 48.0), dx2 = ux + rs * hs.x, dy2 = uy + rs * hs.y; \
		c += gew * Bild.SampleGrad(BildSampler, uv2, dx2, dy2).rgb; \
		fug += gew * float3(BildA.SampleGrad(BildASampler, uv2, dx2, dy2).rg, 0.0); \
		float2 m2 = (BildN.SampleGrad(BildNSampler, uv2, dx2, dy2).xy - Texture2DSampleLevel(BildN, BildNSampler, uv2, 5.0).xy) * 2.0; \
		mikro += gew * (X * m2.x + Y * m2.y); \
	}
SEITE(g3.y, kx, (A * sign(Hang1.x)), U)
SEITE(g3.z, ky, R, (A * sign(Hang1.y)))
#undef SEITE
#else
c = Farbe; fug = float3(Arh.rg, 0.0);
#endif
// Wo das Foto sich trotzdem zöge (Zug, schmale steile Stellen), bleibt von ihm nur die Farbe der Umgebung. Die Form geben dort die
// Krümelfotos, und die liegen nach der Steigung genau an diesem Punkt auf
float3 nf = normalize(A - R * Fein.x - U * Fein.y);
float3 w = pow(abs(normalize(lerp(n, nf, Zug))), float3(4.0, 4.0, 4.0));
w = max(w - 0.02, 0.0); w /= w.x + w.y + w.z;
float px = max(Weit, 0.0) * 0.00055, nah = saturate((30.0 - Weit) / 20.0);
float3 q = P / 5.0 + 0.23, z = P / 1.144 + 0.61;
float lq = max(log2(px * 4096.0 / 5.0) - 0.5, 0.0), lz = max(log2(px * 2048.0 / 1.144) - 0.5, 0.0);
float grob = 0.0, fein = 0.0;
float3 g = float3(0.0, 0.0, 0.0);
#define LAGE(gew, uvq, uvz, X, Y) \
	BRANCH if (gew > 0.0) \
	{ \
		grob += gew * Texture2DSampleLevel(DetA, DetASampler, uvq, lq).g; fein += gew * Texture2DSampleLevel(FeinA, FeinASampler, uvz, lz).g; \
		float2 b = (Texture2DSampleLevel(DetN, DetNSampler, uvq, lq).xy * 2.0 - 1.0) + 0.6 * nah * (Texture2DSampleLevel(FeinN, FeinNSampler, uvz, lz).xy * 2.0 - 1.0); \
		g += gew * (X * b.x - Y * b.y); \
	}
LAGE(w.x, q.yz, z.yz, float3(0.0, 1.0, 0.0), float3(0.0, 0.0, 1.0))
LAGE(w.y, q.xz, z.xz, float3(1.0, 0.0, 0.0), float3(0.0, 0.0, 1.0))
LAGE(w.z, q.xy, z.xy, float3(1.0, 0.0, 0.0), float3(0.0, 1.0, 0.0))
#undef LAGE
float krume = clamp(grob / 0.245, 0.3, 2.2), korn = clamp(fein / 0.245, 0.35, 1.9), stark = max(0.75 * nah, 1.15 * Zug);
c = lerp(c, Texture2DSampleLevel(Bild, BildSampler, float2(UV.x, clamp(UV.y, 0.01, 0.99)), 5.3).rgb, 0.94 * Zug);
fug.rg = lerp(fug.rg, float2(0.85, 0.92), 0.94 * Zug); mikro *= 1.0 - Zug;
c *= lerp(1.0, krume, stark) * lerp(1.0, korn, 0.70 * nah);
c *= lerp(1.3, 1.0, smoothstep(0.02, 0.08, dot(c, float3(0.2126, 0.7152, 0.0722)))); // Humus unter dem Gras blieb fast schwarz (PC-Runde 26)
c *= lerp(0.50, 1.0, smoothstep(0.004, 0.030, UV.y + 0.012 * (krume - 1.0))); // oberste 1,5 cm: Wurzelfilz und Humus. Als helle Platten schauten sie zwischen den Krümeln heraus (PC-Runde 27)
float3 rel = normalize(lerp(normalize(lerp(n, nf, 0.7 * Zug)), Relief, max(g3.x, 0.25) * (1.0 - 0.94 * Zug)));
Hang = normalize(rel + mikro + (g - n * dot(g, n)) * 0.9 * stark);
Schatten = fug.r * lerp(1.0, saturate(0.45 + 0.6 * krume), stark);
Rau = lerp(max(fug.g, 0.80), 0.92, stark);
return c * lerp(0.75, 1.0, Schatten);
"""


def erdwand_material(tex):
    """Schnitt durch den Boden in der Umgebung Natur. UV und Tangenten kommen aus dem Netz, das Relief aus dem Normalenbild."""
    m = new_material("M_Erdwand")
    m.set_editor_property("two_sided", True)
    m.set_editor_property("tangent_space_normal", False)
    S = unreal.MaterialSamplerType
    uv = expr(m, unreal.MaterialExpressionTextureCoordinate, -1300, 0)

    def kanal(nr, y):
        e = expr(m, unreal.MaterialExpressionTextureCoordinate, -1300, y)
        e.set_editor_property("coordinate_index", nr)
        return e
    steht = expr(m, unreal.MaterialExpressionComponentMask, -1100, 550)
    for k in "rgba":
        steht.set_editor_property(k, k == "r")
    MEL.connect_material_expressions(kanal(2, 650), "", steht, "")
    zug = expr(m, unreal.MaterialExpressionComponentMask, -1100, 750)
    for k in "rgba":
        zug.set_editor_property(k, k == "g")
    MEL.connect_material_expressions(kanal(2, 650), "", zug, "")

    def bild(t, art, y, name):
        e = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("texture", t)
        e.set_editor_property("sampler_type", art)
        MEL.connect_material_expressions(uv, "", e, "UVs")
        return e
    welt = expr(m, unreal.MaterialExpressionTransform, -550, 50)      # Vorgabe: von der Tangente in die Welt
    welt.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    if not MEL.connect_material_expressions(bild(tex["wandN"], S.SAMPLERTYPE_NORMAL, 50, "Relief"), "RGB", welt, ""):
        warn("Erdwand: Relief nicht verbunden")
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    cu.set_editor_property("code", ERDWAND_HLSL)
    cu.set_editor_property("description", "Erdwand mit Krümeln für die Nähe")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
    ein = (("Farbe", bild(tex["wandA"], S.SAMPLERTYPE_COLOR, -200, "Farbe"), "RGB"), ("Relief", welt, ""), ("Arh", bild(tex["wandARH"], S.SAMPLERTYPE_MASKS, 300, "Schatten_Rauheit"), "RGB"),
           ("UV", uv, ""), ("Hang1", kanal(1, 500), ""), ("Steht", steht, ""), ("Zug", zug, ""), ("Fein", kanal(3, 850), ""), ("P", expr(m, unreal.MaterialExpressionLocalPosition, -800, 550), ""),
           ("N", expr(m, unreal.MaterialExpressionVertexNormalWS, -800, 650), ""), ("T", expr(m, unreal.MaterialExpressionVertexTangentWS, -1000, 650), ""),
           ("Weit", expr(m, unreal.MaterialExpressionPixelDepth, -800, 750), ""), ("Bild", tex_object(m, tex["wandA"], S.SAMPLERTYPE_COLOR, -800, 850, "Farbe_Seite"), ""),
           ("BildN", tex_object(m, tex["wandN"], S.SAMPLERTYPE_NORMAL, -1000, 850, "Relief_Seite"), ""), ("BildA", tex_object(m, tex["wandARH"], S.SAMPLERTYPE_MASKS, -1000, 1000, "Schatten_Seite"), ""),
           ("DetA", tex_object(m, tex["detA"], S.SAMPLERTYPE_COLOR, -800, 1000, "Koerner_Farbe"), ""), ("DetN", tex_object(m, tex["detN"], S.SAMPLERTYPE_LINEAR_COLOR, -800, 1150, "Koerner_Relief"), ""),
           ("FeinA", tex_object(m, tex["feinA"], S.SAMPLERTYPE_COLOR, -800, 1300, "Fein_Farbe"), ""), ("FeinN", tex_object(m, tex["feinN"], S.SAMPLERTYPE_LINEAR_COLOR, -800, 1450, "Fein_Relief"), ""))
    cu.set_editor_property("inputs", [custom_input(n) for n, _, _ in ein])
    cu.set_editor_property("additional_outputs", [custom_output("Hang", F3), custom_output("Rau", F1), custom_output("Schatten", F1)])
    for name, src, aus in ein:
        if not MEL.connect_material_expressions(src, aus, cu, name):
            warn("Erdwand: Eingang %s nicht verbunden" % name)
    P = unreal.MaterialProperty
    for aus, ziel in (("", P.MP_BASE_COLOR), ("Hang", P.MP_NORMAL), ("Rau", P.MP_ROUGHNESS), ("Schatten", P.MP_AMBIENT_OCCLUSION)):
        MEL.connect_material_property(cu, aus, ziel)
    MEL.connect_material_property(const1(m, 0.25, -300, 400), "", P.MP_SPECULAR)
    return finish(m)


XRAY_HLSL = r"""
// Röntgen wie im Unity-Prototyp (AntSimXRay.shader): Farbe = Tiefe unter der ursprünglichen Oberfläche,
// orange flach -> grün -> blau ab 10 cm; Kanten (streifender Blick) leuchten stärker.
float d = saturate((SoilTop - P.z) / DepthRange);
float3 cA = float3(1.0, 0.45, 0.08), cB = float3(0.2, 1.0, 0.3), cC = float3(0.15, 0.4, 1.0);
float3 c = d < 0.5 ? lerp(cA, cB, d * 2.0) : lerp(cB, cC, d * 2.0 - 1.0);
float f = 1.0 - abs(dot(normalize(N), normalize(V)));
return c * (0.12 + 0.9 * f * f) * Strength;
"""


XRAY_ERDE_HLSL = r"""
float d = max(Oben - P.z, 0.0);
float3 erde = lerp(float3(0.016, 0.0115, 0.0075), float3(0.0075, 0.0055, 0.0042), saturate(d / Oben));
return erde + float3(0.030, 0.022, 0.013) * exp(-d * 1.6);
"""


def xray_material():
    m = new_material("M_Roentgen")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    cu.set_editor_property("code", XRAY_HLSL)
    cu.set_editor_property("description", "Röntgen: Farbe nach Tiefe")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [custom_input(n) for n in ["P", "N", "V", "SoilTop", "DepthRange", "Strength"]])
    srcs = (
        (expr(m, unreal.MaterialExpressionLocalPosition, -800, -200), "P"),
        (expr(m, unreal.MaterialExpressionVertexNormalWS, -800, -100), "N"),
        (expr(m, unreal.MaterialExpressionCameraVectorWS, -800, 0), "V"),
        (scalar_param(m, "SoilTop", SOIL, -800, 100), "SoilTop"),
        (scalar_param(m, "DepthRange", 10.0, -800, 200), "DepthRange"),
        (scalar_param(m, "Strength", 0.35, -800, 300), "Strength"),
    )
    for src, name in srcs:
        if not MEL.connect_material_expressions(src, "", cu, name):
            warn("Röntgen: Eingang %s nicht verbunden" % name)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def xray_soil_material():
    """Röntgen: die Erde als zart durchscheinender brauner Block (AAntTerrarium::BuildStaticParts). Oben ein weicher heller Saum,
    damit man die Oberfläche erkennt."""
    m = new_material("M_RoentgenErde")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    cu.set_editor_property("code", XRAY_ERDE_HLSL)
    cu.set_editor_property("description", "Röntgen: Umriss der Erde")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [custom_input("P"), custom_input("Oben")])
    # Ort in der Welt: der Block ist ein gestreckter Würfel, das Terrarium steht im Ursprung
    MEL.connect_material_expressions(expr(m, unreal.MaterialExpressionWorldPosition, -600, 0), "", cu, "P")
    MEL.connect_material_expressions(const1(m, SOIL, -600, 150), "", cu, "Oben")
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def glow_material():
    """Duftspur-Punkte: leuchten in der Farbe "Color" (vom Terrarium-Actor je Duftart gesetzt)."""
    m = new_material("M_Duft")
    use_with_instancing(m)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = vector_param(m, "Color", (0.1, 0.35, 1.0), -600, 0)
    mul = expr(m, unreal.MaterialExpressionMultiply, -350, 0)
    mul.set_editor_property("const_b", 4.0)
    MEL.connect_material_expressions(col, "", mul, "A")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


PANE_HLSL = r"""
// Glasscheibe: klar von vorn, streifend spiegelt sie das Zimmer. N = Normale, V = Richtung zur Kamera, D = Abstand (cm),
// Bild = Zimmer in Spiegelrichtung, Raum = seine Helligkeit (folgt der Tageszeit), Spiegel = Stärke der Spiegelung.
// R = Spiegelrichtung, Fenster = Helligkeit des Zimmerfensters, aus dem die Sonne kommt (rechts vorn, 0 = aus).
float nv = saturate(abs(dot(normalize(N), normalize(V))));
float q = 1.0 - nv;
float f = min(0.08 + 0.92 * q * q * q * q * q, 0.45);   // vorderer und hinterer Übergang zusammen
float nah = saturate((D - 1.0) / 7.0);                  // nah an der Kamera verschwindet die Scheibe, wie direkt am Glas
Opac = nah * (0.015 + 0.10 * q * q * q);
float3 bild = min(Bild, float3(3.0, 3.0, 3.0));         // helle Fenster und Lampen blenden nicht
// Fenster mit Sprossen: im Zimmerfoto liegt dort nur eine graue Wand. Weiche Ränder, bei streifendem Blick gedeckelt.
float2 w = float2(atan2(R.y, -R.x), asin(clamp(R.z, -1.0, 1.0))) * 57.2958 - float2(12.0, 8.0);  // Grad ab Fenstermitte
float2 rand = smoothstep(float2(13.0, 24.0), float2(3.0, 11.0), abs(w));
float2 sprosse = smoothstep(0.4, 1.2, abs(w - float2(0.0, 5.0)));
float3 scheibe = float3(1.0, 0.93, 0.82) * (Fenster * rand.x * rand.y * sprosse.x * sprosse.y);
return ((bild * f + scheibe * min(f, 0.14)) * Spiegel + float3(0.10, 0.22, 0.18) * Opac) * Raum * nah;
"""


def pane_material(cube):
    """Ebene Scheiben. Unbeleuchtet und vormultipliziert: Bei normalem durchsichtigem Glas schwächt Unreal die Spiegelung
    mit der Deckkraft (3 %) ab, dann sieht man gar kein Glas. Die Spiegelung kommt aus demselben Foto wie der Hintergrund."""
    m = new_material("M_Glas")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    try:
        m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_AFTER_DOF)
    except Exception as e:  # noqa: BLE001
        warn("Glas nach Unschärfe: %s" % e)
    ts = expr(m, unreal.MaterialExpressionTextureSample, -900, -300)
    ts.set_editor_property("texture", cube)
    setp(ts, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    refl = expr(m, unreal.MaterialExpressionReflectionVectorWS, -1100, -300)
    MEL.connect_material_expressions(refl, "", ts, "UVs")
    raum = scalar_param(m, "Raum", ROOM_BRIGHTNESS, -900, 300)
    setp(raum, "use_custom_primitive_data", True)       # AAntTerrarium::SetRoomLight
    setp(raum, "primitive_data_index", 0)
    cu = expr(m, unreal.MaterialExpressionCustom, -400, 0)
    cu.set_editor_property("code", PANE_HLSL)
    cu.set_editor_property("description", "Glasscheibe")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = (("N", expr(m, unreal.MaterialExpressionVertexNormalWS, -900, 0), ""),
           ("V", expr(m, unreal.MaterialExpressionCameraVectorWS, -900, 100), ""),
           ("D", expr(m, unreal.MaterialExpressionPixelDepth, -900, 200), ""),
           ("Bild", ts, "RGB"), ("Raum", raum, ""),
           ("Spiegel", scalar_param(m, "Spiegelung", 0.8, -900, 400), ""), ("R", refl, ""),
           ("Fenster", scalar_param(m, "Fenster", 2.0, -900, 500), ""))  # 4,5 mit harten Rändern wirkte von links wie ein milchiger Streifen
    cu.set_editor_property("inputs", [custom_input(n) for n, _, _ in ins])
    cu.set_editor_property("additional_outputs", [custom_output("Opac", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
    for n, src, out in ins:
        if not MEL.connect_material_expressions(src, out, cu, n):
            warn("Glas: Eingang %s nicht verbunden" % n)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(cu, "Opac", unreal.MaterialProperty.MP_OPACITY)
    return finish(m)


EDGE_HLSL = r"""
// Schnittkante: Man schaut tief ins Glas hinein. Gerade darauf fast schwarzgrün, schräg heller; das Grün schwankt leicht.
float nv = saturate(abs(dot(normalize(N), normalize(V))));
float q = 1.0 - nv;
float w = sin(P.x * 1.9 + P.y * 2.7 + P.z * 1.3) * sin(P.x * 0.7 - P.y * 1.1 + P.z * 3.1);
return lerp(float3(0.005, 0.024, 0.018), float3(0.030, 0.095, 0.072), q * q) * (1.0 + 0.35 * w);
"""


def edge_material():
    """Deckend und nicht spiegelglatt: Durchsichtig und glatt funkelten die schmalen Flächen bunt."""
    m = new_material("M_Glaskante")
    cu = expr(m, unreal.MaterialExpressionCustom, -400, 0)
    cu.set_editor_property("code", EDGE_HLSL)
    cu.set_editor_property("description", "Glaskante")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = (("N", expr(m, unreal.MaterialExpressionVertexNormalWS, -900, 0)),
           ("V", expr(m, unreal.MaterialExpressionCameraVectorWS, -900, 100)),
           ("P", expr(m, unreal.MaterialExpressionWorldPosition, -900, 200)))
    cu.set_editor_property("inputs", [custom_input(n) for n, _ in ins])
    for n, src in ins:
        if not MEL.connect_material_expressions(src, "", cu, n):
            warn("Glaskante: Eingang %s nicht verbunden" % n)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(const1(m, 0.14, -400, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(const1(m, 0.5, -400, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    return finish(m)


def glass_material(name="M_Glas", curved=False):
    """Scheibenglas. curved: rundes Glas mit Glanzstreifen der Lampe und Spiegelung des Zimmers, damit man die Wölbung
    sieht. Dafür vormultipliziert (Alpha Composite): die Spiegelung wird nicht mit der kleinen Deckkraft abgeschwächt."""
    m = new_material(name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE if curved else unreal.BlendMode.BLEND_TRANSLUCENT)
    try:
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING if curved
                              else unreal.TranslucencyLightingMode.TLM_SURFACE)
    except Exception as e:  # noqa: BLE001
        warn("Glas-Lichtmodus: %s" % e)
    # Glas nicht von der Makro-Unschärfe verwischen lassen
    try:
        m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_AFTER_DOF)
    except Exception as e:  # noqa: BLE001
        warn("Glas nach Unschärfe: %s" % e)
    # Nah an der Kamera wird die Scheibe unsichtbar (wie ein Auge direkt am Glas): ab 8 cm voll, unter 1 cm weg.
    pd = expr(m, unreal.MaterialExpressionPixelDepth, -900, 150)
    sub = expr(m, unreal.MaterialExpressionSubtract, -750, 150)
    sub.set_editor_property("const_b", 1.0)
    div = expr(m, unreal.MaterialExpressionDivide, -620, 150)
    div.set_editor_property("const_b", 7.0)
    sat = expr(m, unreal.MaterialExpressionSaturate, -500, 150)
    MEL.connect_material_expressions(pd, "", sub, "A")
    MEL.connect_material_expressions(sub, "", div, "A")
    MEL.connect_material_expressions(div, "", sat, "")
    op = expr(m, unreal.MaterialExpressionMultiply, -350, 100)
    # Von vorn fast unsichtbar, bei streifendem Blick deckender: so sieht man auch das runde Glas vor der Erde
    fr = expr(m, unreal.MaterialExpressionFresnel, -900, 0)
    setp(fr, "exponent", 4.0)
    setp(fr, "base_reflect_fraction", 0.0)
    edge = expr(m, unreal.MaterialExpressionMultiply, -700, 0)
    edge.set_editor_property("const_b", 0.17)
    MEL.connect_material_expressions(fr, "", edge, "A")
    base = expr(m, unreal.MaterialExpressionAdd, -520, 0)
    base.set_editor_property("const_b", 0.03)
    MEL.connect_material_expressions(edge, "", base, "A")
    MEL.connect_material_expressions(sat, "", op, "A")
    MEL.connect_material_expressions(base, "", op, "B")
    sp = expr(m, unreal.MaterialExpressionMultiply, -350, 300)
    sp.set_editor_property("const_b", 0.35 if curved else 0.25)
    MEL.connect_material_expressions(sat, "", sp, "A")
    color = const3(m, (0.72, 0.84, 0.82), -400, 0)
    if curved:
        pre = expr(m, unreal.MaterialExpressionMultiply, -200, 0)
        MEL.connect_material_expressions(color, "", pre, "A")
        MEL.connect_material_expressions(op, "", pre, "B")
        color = pre
    MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(const1(m, 0.1 if curved else 0.05, -400, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    return finish(m)


def tube_material():
    """Klarer Kunststoffschlauch: von vorne durchsichtig, zum Rand hin sichtbar (Fresnel), mit Glanzlichtern."""
    m = new_material("M_Schlauch")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try:
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    except Exception as e:  # noqa: BLE001
        warn("M_Schlauch Lichtmodus: %s" % e)
    fr = expr(m, unreal.MaterialExpressionFresnel, -700, 100)
    setp(fr, "exponent", 2.5)
    setp(fr, "base_reflect_fraction", 0.0)
    mul = expr(m, unreal.MaterialExpressionMultiply, -500, 100)
    mul.set_editor_property("const_b", 0.55)
    MEL.connect_material_expressions(fr, "", mul, "A")
    add = expr(m, unreal.MaterialExpressionAdd, -350, 100)
    add.set_editor_property("const_b", 0.1)
    MEL.connect_material_expressions(mul, "", add, "A")
    MEL.connect_material_property(const3(m, (0.62, 0.72, 0.74), -400, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(add, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(const1(m, 0.08, -400, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(const1(m, 0.6, -400, 350), "", unreal.MaterialProperty.MP_SPECULAR)
    return finish(m)


HEAT_HLSL = r"""
// Heizfolie für Terrarien: schwarzer Kunststoff mit waagerechten Kohlestreifen, zwei Kupferbahnen und verschweißtem Rand.
// Liegt an der Seitenscheibe (Unreal ±Y), darum u = X und v = Z in cm.
float u = P.x, v = P.z;
float rand = min(Halb - abs(u), min(v - Unten, Oben - v));
float kern = smoothstep(0.26, 0.30, rand);
float fw = max(0.02, 0.0012 * distance(Kamera, P));
float s = abs(frac((v - Unten) / 0.95) - 0.5) * 0.95;
float streifen = kern * (1.0 - smoothstep(0.38 - fw, 0.38 + fw, s));
float bahn = kern * (1.0 - smoothstep(0.17 - fw, 0.17 + fw, abs(abs(u) - (Halb - 0.62))));
// feines Gewebe der Trägerfolie, aus der Ferne ausgeblendet
float web = 0.5 + 0.5 * sin(u * 95.0) * sin(v * 95.0);
web = lerp(web, 0.5, saturate(distance(Kamera, P) / 25.0 - 0.2));
float3 col = lerp(float3(0.030, 0.030, 0.032), float3(0.050, 0.050, 0.053), kern) * lerp(0.8, 1.2, web);
col = lerp(col, float3(0.014, 0.014, 0.015) * lerp(0.9, 1.1, web), streifen);
col = lerp(col, float3(0.24, 0.115, 0.060), bahn);
Rough = lerp(lerp(0.34, 0.42, kern), 0.50, streifen) + 0.06 * (web - 0.5);
Leucht = Glow * float3(0.020, 0.0030, 0.0006) * streifen; // warm, aber sie leuchtet nicht
return col;
"""


def heatmat_material():
    """Heizmatte außen an der Wärmeseite. Glow 0..1 (0 im Röntgenbild); Unten, Oben, Halb = Maße in cm (AntHabitatComponent)."""
    m = new_material("M_Heizmatte")
    setp(m, "used_with_nanite", True)  # glTF-Import schaltet Nanite für die gebogene Matte ein
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    cu.set_editor_property("code", HEAT_HLSL)
    cu.set_editor_property("description", "Heizfolie")
    T = unreal.CustomMaterialOutputType
    cu.set_editor_property("output_type", T.CMOT_FLOAT3)
    srcs = (("P", expr(m, unreal.MaterialExpressionWorldPosition, -800, -200)),
            ("Kamera", expr(m, unreal.MaterialExpressionCameraPositionWS, -800, -100)),
            ("Unten", scalar_param(m, "Unten", 1.2, -800, 0)), ("Oben", scalar_param(m, "Oben", 5.04, -800, 100)),
            ("Halb", scalar_param(m, "Halb", 4.2, -800, 200)), ("Glow", scalar_param(m, "Glow", 1.0, -800, 300)))
    cu.set_editor_property("inputs", [custom_input(n) for n, _ in srcs])
    cu.set_editor_property("additional_outputs", [custom_output("Rough", T.CMOT_FLOAT1), custom_output("Leucht", T.CMOT_FLOAT3)])
    for name, src in srcs:
        if not MEL.connect_material_expressions(src, "", cu, name):
            warn("Heizmatte: Eingang %s nicht verbunden" % name)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Leucht", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


HOLZ_HLSL = r"""
// Tischplatte. Matt geölte Eiche: Das Foto ist unter der Lampe kräftig orange (PC-Runde 14: 147/92/49), darum Farbe
// zurücknehmen und abdunkeln. Dazu Tiefenunschärfe nur für den Tisch: Was hinter dem Becken liegt, wird weich, und an den
// hinteren Kanten geht das Holz über die Breite dieser Unschärfe in das Zimmerfoto über. Die Kamera selbst rechnet in der
// Gesamtansicht keine Unschärfe, darum stand die Kante vorher messerscharf vor dem weichen Zimmer.
// Mitte/Halb = Lage und halbe Größe der Platte (cm, AAntTerrarium::SetRoomLight), Halb 0 = kein Übergang.
float3 zumPunkt = P - Kamera;
float weg = max(length(zumPunkt), 0.1);
float3 d = zumPunkt / weg;
float scharf = length(Kamera - float3(MitteX, MitteY, P.z + 10.0));   // scharf gestellt ist auf das Becken
float breite = 0.04 * saturate(1.0 - scharf / weg);                  // Unschärfe im Bogenmaß
float weich = 0.0;
if (HalbX > 0.0 && HalbY > 0.0)
{
	for (int i = 0; i < 4; i++)
	{
		float2 n = i == 0 ? float2(1.0, 0.0) : i == 1 ? float2(-1.0, 0.0) : i == 2 ? float2(0.0, 1.0) : float2(0.0, -1.0);
		float halb = i < 2 ? HalbX : HalbY;
		float2 mitte = float2(MitteX, MitteY);
		if (halb - dot(Kamera.xy - mitte, n) <= 0.0) continue;       // vordere Kante: dahinter liegt nur Tisch
		float3 a = zumPunkt + float3(n * (halb - dot(P.xy - mitte, n)), 0.0);
		float3 e = cross(a, float3(-n.y, n.x, 0.0));                 // Ebene durch Kamera und Kante
		float winkel = abs(dot(e, d)) / max(length(e), 1e-4);
		weich = max(weich, 1.0 - smoothstep(0.0, max(breite, 1e-4), winkel));
	}
}
float stufe = log2(max(1.0, breite / 0.001));                        // 0.001 = zwei Bildpunkte
float2 uv = P.xy / GROESSE;                                          // wirkliche Größe des Fotos
#if PIXELSHADER && !RAYHITGROUPSHADER
float3 foto = Texture2DSampleBias(Foto, FotoSampler, uv, stufe).rgb;
#else
float3 foto = Texture2DSample(Foto, FotoSampler, uv).rgb;
#endif
//FARBE
Normale = normalize(lerp(Nor, float3(0.0, 0.0, 1.0), saturate(stufe / 4.0)));
Leucht = Bild * TOENUNG * (Raum * weich);                            // wie M_Zimmer oder M_Natur
Rauh = lerp(saturate(Rau * 0.85), 1.0, weich);                       // etwas glatter als im Foto: spiegelt streifend das Zimmer
Glanz = 0.5 * (1.0 - weich);
return foto * (1.0 - weich);
"""


EICHE_HLSL = "foto = lerp(foto, dot(foto, float3(0.2126, 0.7152, 0.0722)).xxx, 0.30) * float3(0.70, 0.73, 0.68);"
# Waldboden: feines Erdfoto, dunkler Humus, große feuchte und moosige Flecken gegen die Wiederholung des Fotos
WALD_HLSL = """
float fleck = sin(P.x * 0.21 + 1.7 * sin(P.y * 0.13)) * sin(P.y * 0.17 + 1.3 * sin(P.x * 0.11 + 2.0));
float hell = dot(foto, float3(0.2126, 0.7152, 0.0722));
foto = lerp(hell * float3(0.62, 0.46, 0.31), hell * float3(0.30, 0.42, 0.13), smoothstep(0.05, 0.55, fleck)) * (0.85 + 0.3 * fleck);
"""
ZIMMER_TON, NATUR_TON = (1.10, 1.0, 0.86), (1.04, 1.0, 0.90)
NATUR_BRIGHTNESS = 0.30  # zu wald_2k.hdr: dunkle Stämme, helle Lücken (0,55 war in Runde 24 überstrahlt). Das alte Foto (0,80) war auf dem PC eine leere, blasse Fläche (Runde 22)


def wood_material(tex, cube=None, name="M_Holz", farbe="diff", groesse=120.0, code=EICHE_HLSL, ton=ZIMMER_TON):
    m = new_material(name)
    wp = expr(m, unreal.MaterialExpressionWorldPosition, -900, 0)
    mask = expr(m, unreal.MaterialExpressionComponentMask, -750, 0)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    mask.set_editor_property("b", False)
    mask.set_editor_property("a", False)
    div = expr(m, unreal.MaterialExpressionDivide, -600, 0)
    div.set_editor_property("const_b", groesse)  # wie uv in HOLZ_HLSL
    MEL.connect_material_expressions(wp, "", mask, "")
    MEL.connect_material_expressions(mask, "", div, "A")
    S = unreal.MaterialSamplerType
    outs = []
    for i, (key, sampler) in enumerate((("nor", S.SAMPLERTYPE_NORMAL), ("arm", S.SAMPLERTYPE_MASKS))):
        ts = expr(m, unreal.MaterialExpressionTextureSample, -400, 250 + i * 250)
        ts.set_editor_property("texture", tex[key])
        ts.set_editor_property("sampler_type", sampler)
        MEL.connect_material_expressions(div, "", ts, "UVs")
        outs.append(ts)

    def vom_spiel(name, index, y):  # Werte aus AAntTerrarium::SetRoomLight
        p = scalar_param(m, name, 0.0, -400, y)
        setp(p, "use_custom_primitive_data", True)
        setp(p, "primitive_data_index", index)
        return p

    cu = expr(m, unreal.MaterialExpressionCustom, 0, 0)
    cu.set_editor_property("code", HOLZ_HLSL.replace("//FARBE", code).replace("GROESSE", "%.1f" % groesse)
                           .replace("TOENUNG", "float3(%.3f, %.3f, %.3f)" % ton))
    cu.set_editor_property("description", "Tischplatte mit weicher Hinterkante")
    F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
    cu.set_editor_property("output_type", F3)
    ins = [("P", wp, ""), ("Kamera", expr(m, unreal.MaterialExpressionCameraPositionWS, -900, 200), ""),
           ("Foto", tex_object(m, tex[farbe], S.SAMPLERTYPE_COLOR, -400, 0, "Foto"), ""),
           ("Nor", outs[0], "RGB"), ("Rau", outs[1], "G"),
           ("Raum", vom_spiel("Raum", 0, 800), ""), ("MitteX", vom_spiel("MitteX", 1, 880), ""),
           ("MitteY", vom_spiel("MitteY", 2, 960), ""), ("HalbX", vom_spiel("HalbX", 3, 1040), ""),
           ("HalbY", vom_spiel("HalbY", 4, 1120), "")]
    if cube is not None:
        neg = expr(m, unreal.MaterialExpressionMultiply, -650, 1250)
        neg.set_editor_property("const_b", -1.0)
        MEL.connect_material_expressions(expr(m, unreal.MaterialExpressionCameraVectorWS, -800, 1250), "", neg, "A")
        bild = expr(m, unreal.MaterialExpressionTextureSample, -400, 1250)
        bild.set_editor_property("texture", cube)
        setp(bild, "sampler_type", S.SAMPLERTYPE_LINEAR_COLOR)
        MEL.connect_material_expressions(neg, "", bild, "UVs")
        ins.append(("Bild", bild, "RGB"))
    else:
        ins.append(("Bild", const3(m, (0.0, 0.0, 0.0), -400, 1250), ""))
    cu.set_editor_property("inputs", [custom_input(n) for n, _, _ in ins])
    cu.set_editor_property("additional_outputs", [custom_output("Normale", F3), custom_output("Leucht", F3),
                                                  custom_output("Rauh", F1), custom_output("Glanz", F1)])
    for n, src, out in ins:
        if not MEL.connect_material_expressions(src, out, cu, n):
            warn("Holz: Eingang %s nicht verbunden" % n)
    P = unreal.MaterialProperty
    for out, ziel in (("", P.MP_BASE_COLOR), ("Normale", P.MP_NORMAL), ("Leucht", P.MP_EMISSIVE_COLOR),
                      ("Rauh", P.MP_ROUGHNESS), ("Glanz", P.MP_SPECULAR)):
        MEL.connect_material_property(cu, out, ziel)
    MEL.connect_material_property(outs[1], "R", P.MP_AMBIENT_OCCLUSION)
    return finish(m)


ROOM_BRIGHTNESS = 0.2  # Zimmer am sonnigen Nachmittag: heller, aber dunkler als das Terrarium


def backdrop_material(cube, name="M_Zimmer", brightness=ROOM_BRIGHTNESS, farbton=ZIMMER_TON):
    """Zimmer oder Wald im Hintergrund: das HDRI-Foto auf einer großen Kugel (nur Anzeige, wirft kein Licht)."""
    m = new_material(name)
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
    # Zimmer gedimmt und etwas wärmer: das graue Foto ließ das ganze Bild kalt wirken
    dim = expr(m, unreal.MaterialExpressionMultiply, -250, 0)
    MEL.connect_material_expressions(ts, "RGB", dim, "A")
    MEL.connect_material_expressions(scalar_param(m, "Brightness", brightness, -450, 250), "", dim, "B")
    warm = expr(m, unreal.MaterialExpressionConstant3Vector, -250, 250)
    warm.set_editor_property("constant", unreal.LinearColor(farbton[0], farbton[1], farbton[2], 1.0))
    ton = expr(m, unreal.MaterialExpressionMultiply, -100, 0)
    MEL.connect_material_expressions(dim, "", ton, "A")
    MEL.connect_material_expressions(warm, "", ton, "B")
    licht = expr(m, unreal.MaterialExpressionMultiply, 50, 0)  # Farbe des Lichts: nachts und bei Rotlicht (AntHabitatComponent)
    MEL.connect_material_expressions(ton, "", licht, "A")
    MEL.connect_material_expressions(vector_param(m, "Licht", (1.0, 1.0, 1.0), -250, 400), "", licht, "B")
    MEL.connect_material_property(licht, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


BLAETTER_HLSL = r"""
// Sonne durch ein Blätterdach: Schatten echter Blattformen (Laubschatten.png aus Tools/Zimmer/laub_backen.py), quer zur
// Sonnenrichtung (NatureSunDir in AntHabitatComponent.cpp), damit Halme und Steine den Schatten fortsetzen. Das gerechnete
// Rauschen davor sah auf der Erdwand wie weiche Wolken aus (PC-Runde 22).
float3 s = normalize(float3(0.566, -0.252, -0.784));
float3 a = normalize(cross(s, float3(0.0, 0.0, 1.0)));
float2 q = float2(dot(P, a), dot(P, cross(s, a)));
// zwei Lagen schwanken verschieden im Luftzug: der Zweig dicht über dem Boden wenig und zittrig, das Laub oben weit und träge
float2 nah = q + float2(0.22 * sin(Zeit * 1.1) + 0.08 * sin(Zeit * 2.7 + q.y * 0.15), 0.16 * sin(Zeit * 0.9 + 1.0));
float2 fern = q + float2(0.9 * sin(Zeit * 0.37), 0.6 * sin(Zeit * 0.29 + 2.0) + 0.3 * sin(Zeit * 0.8 + q.x * 0.05));
float licht = Texture2DSampleLevel(Laub, LaubSampler, nah / 44.0, 0.0).r;
licht *= Texture2DSampleLevel(Laub, LaubSampler, float2(0.8 * fern.x - 0.6 * fern.y, 0.6 * fern.x + 0.8 * fern.y) / 66.0 + float2(0.37, 0.11), 0.0).g;
return lerp(0.26, 1.0, licht);   // ganz dunkel wird es nie: Licht kommt auch durch die Blätter
"""


def leaf_light_material(laub):
    """Lichtfunktion der Sonne in der Umgebung „Natur“ (UAntHabitatComponent::ShowNature)."""
    m = new_material("M_Blaetterlicht")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    cu = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    cu.set_editor_property("code", BLAETTER_HLSL)
    cu.set_editor_property("description", "Sonne durch Blätter")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    cu.set_editor_property("inputs", [custom_input("P"), custom_input("Zeit"), custom_input("Laub")])
    MEL.connect_material_expressions(expr(m, unreal.MaterialExpressionWorldPosition, -600, 0), "", cu, "P")
    MEL.connect_material_expressions(expr(m, unreal.MaterialExpressionTime, -600, 150), "", cu, "Zeit")
    MEL.connect_material_expressions(tex_object(m, laub, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -600, 300, "Laub"), "", cu, "Laub")
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


# ---------------------------------------------------------------------------------------------- Szene

def spawn(cls, loc, rot=None, label=None):
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    a = sub.spawn_actor_from_class(cls, loc, rot or unreal.Rotator(0, 0, 0))
    if a is not None and label:
        a.set_actor_label(label)
    return a


def V(x, y, z):
    return unreal.Vector(x, y, z)


def look(pos, target):
    return unreal.MathLibrary.find_look_at_rotation(pos, target)


def build():
    """Generator: gibt nach jedem großen Schritt die Anzahl Frames zurück, die Unreal Luft bekommen soll
    (init_unreal.py führt ihn Schritt für Schritt aus). So blockiert das Skript nie das Speichern."""
    if os.path.exists(done_marker()):
        os.remove(done_marker())
    raw = raw_dir()
    for d in (MATS, TEX):
        if not EAL.does_directory_exist(d):
            EAL.make_directory(d)

    # --- Texturen -------------------------------------------------------------------------------
    tex = {
        "detA": import_texture(os.path.join(raw, "SandDetail_Albedo.jpg"), "T_SandDetail_Albedo", "color"),
        "detN": import_texture(os.path.join(raw, "SandDetail_Normal.jpg"), "T_SandDetail_Normal", "vector"),
        "detARM": import_texture(os.path.join(raw, "SandDetail_ARM.jpg"), "T_SandDetail_ARM", "linear"),
        "feinA": import_texture(os.path.join(raw, "ErdeFein_Albedo.jpg"), "T_ErdeFein_Albedo", "color"),
        "feinN": import_texture(os.path.join(raw, "ErdeFein_Normal.jpg"), "T_ErdeFein_Normal", "vector"),
        "wandA": import_texture(os.path.join(raw, "Erdwand_Farbe.jpg"), "T_Erdwand_Farbe", "color"),
        "wandN": import_texture(os.path.join(raw, "Erdwand_Normal.jpg"), "T_Erdwand_Normal", "normal"),
        "wandARH": import_texture(os.path.join(raw, "Erdwand_ARH.jpg"), "T_Erdwand_ARH", "linear"),
        "mac": import_texture(os.path.join(raw, "SandMacro_Albedo.jpg"), "T_SandMacro_Albedo", "color"),
        "diff": import_texture(os.path.join(raw, "oak_wood_planks_diff_2k.jpg"), "T_Holz_Farbe", "color"),
        "nor": import_texture(os.path.join(raw, "oak_wood_planks_nor_gl_2k.jpg"), "T_Holz_Normal", "normal"),
        "arm": import_texture(os.path.join(raw, "oak_wood_planks_arm_1k.jpg"), "T_Holz_ARM", "linear"),
    }
    # ganz nah liegt das feinste Bodenfoto direkt vor der Kamera: immer voll geladen, nie eine unscharfe Stufe
    for k in ("feinA", "feinN"):
        setp(tex[k], "never_stream", True)
    yield 10
    hdri = None
    try:
        for x in import_file(os.path.join(raw, "zimmer_1k.hdr"), TEX, "T_Zimmer_HDRI"):
            if isinstance(x, unreal.TextureCube):
                hdri = x
        if hdri is None:
            x = unreal.load_asset(TEX + "/T_Zimmer_HDRI")
            if isinstance(x, unreal.TextureCube):
                hdri = x
        if hdri is None:
            warn("HDRI wurde nicht als Cubemap importiert – Himmel wird stattdessen live erfasst")
    except Exception as e:  # noqa: BLE001
        warn("HDRI-Import fehlgeschlagen: %s" % e)
    yield 10

    # --- Materialien ----------------------------------------------------------------------------
    sand_material(tex)
    erdwand_material(tex)
    xray_material()
    xray_soil_material()
    glow_material()
    if hdri is not None:
        pane_material(hdri)
    else:
        glass_material()
    glass_material("M_GlasRund", curved=True)
    wood_material(tex, hdri)
    # Farben wie im Unity-Prototyp/Bildtest (linear)
    simple_material("M_Ameise", (0.0039, 0.0035, 0.0031), 0.35, 0.5)
    simple_material("M_Jungtier", (0.147, 0.089, 0.055), 0.45, 0.5)
    simple_material("M_Brut", (0.85, 0.79, 0.60), 0.5, 0.4, subsurface=(0.9, 0.75, 0.5))
    simple_material("M_Korn", (0.16, 0.10, 0.06), 0.85, 0.4)
    simple_material("M_Honig", (0.55, 0.26, 0.02), 0.08, 0.6, subsurface=(0.9, 0.45, 0.05))
    simple_material("M_Rahmen", (0.02, 0.02, 0.022), 0.35, 0.5, instanced=False)
    # Feste Umgebung (AntHabitatComponent): Schalen, Zuckerwasser, Wasser, Insekt, Blattlauspflanze, Heizmatte
    simple_material("M_Schale", (0.78, 0.78, 0.75), 0.35, 0.5, instanced=False)
    simple_material("M_Pflanze", (0.10, 0.17, 0.05), 0.55, 0.4, subsurface=(0.3, 0.6, 0.1), instanced=False)
    # Deckende, spiegelnde Flüssigkeit: durchsichtiges Wasser in einer hellen Schale sah auf dem PC leer aus
    simple_material("M_Zuckerwasser", (0.42, 0.17, 0.015), 0.04, 0.6, instanced=False)
    simple_material("M_Wasser", (0.1, 0.22, 0.28), 0.03, 0.6, instanced=False)
    tube_material()
    # Rahmenloses Glasbecken: grünliche Schnittkanten, milchige Silikonfugen (AAntTerrarium::BuildStaticParts)
    edge_material()
    simple_material("M_Silikon", (0.10, 0.13, 0.125), 0.4, 0.4, instanced=False)
    heatmat_material()
    m_zimmer = backdrop_material(hdri) if hdri is not None else None
    # Umgebung „Natur“ (Einstellungen oder ant.umgebung 1): Waldbach statt Zimmer, Waldboden statt Tisch, Sonne durch Blätter
    natur = None
    try:
        for x in list(import_file(os.path.join(raw, "natur_1k.hdr"), TEX, "T_Natur_HDRI")) + [unreal.load_asset(TEX + "/T_Natur_HDRI")]:
            if isinstance(x, unreal.TextureCube):
                natur = x
    except Exception as e:  # noqa: BLE001
        warn("Natur-Foto: %s" % e)
    if natur is not None:
        # sichtbar ist ein eigenes, kontrastreiches Waldbild, das Himmelslicht kommt weiter aus natur_1k.hdr
        wald = None
        try:
            for x in list(import_file(os.path.join(raw, "wald_2k.hdr"), TEX, "T_Wald_HDRI")) + [unreal.load_asset(TEX + "/T_Wald_HDRI")]:
                if isinstance(x, unreal.TextureCube):
                    wald = x
        except Exception as e:  # noqa: BLE001
            warn("Wald-Foto: %s" % e)
        setp(wald or natur, "never_stream", True)
        backdrop_material(wald or natur, "M_Natur", NATUR_BRIGHTNESS, NATUR_TON)
        wood_material(tex, wald or natur, "M_Waldboden", "feinA", 9.0, WALD_HLSL, NATUR_TON)
        laub = import_texture(os.path.join(raw, "Laubschatten.png"), "T_Laubschatten", "linear")
        setp(laub, "never_stream", True)
        leaf_light_material(laub)
    else:
        warn("Natur-Foto wurde nicht als Cubemap importiert – die Umgebung bleibt das Zimmer")
    try:
        import ae_materialien_ameisen  # noqa: F401  (Ameisen-Darstellung, eigener Teil)
        import importlib
        importlib.reload(ae_materialien_ameisen)
        helpers = dict(new_material=new_material, expr=expr, const1=const1, const3=const3, finish=finish,
                       simple_material=simple_material, import_texture=import_texture, scalar_param=scalar_param,
                       vector_param=vector_param, setp=setp, log=log, warn=warn, MATS=MATS, TEX=TEX, raw_dir=raw)
        ae_materialien_ameisen.build(helpers)
        log("Ameisen-Materialien angelegt (ae_materialien_ameisen.py)")
    except ImportError:
        pass
    except Exception as e:  # noqa: BLE001
        warn("ae_materialien_ameisen.py fehlgeschlagen: %s" % e)
    yield 5
    try:
        import ae_deko  # natürliche Deko: Moos, Kies, Steine, Pflanzen (Rohdaten/Deko)
        import importlib
        importlib.reload(ae_deko)
        deko_helpers = dict(soil=SOIL, new_material=new_material, expr=expr, const1=const1, const3=const3, finish=finish,
                            import_texture=import_texture, import_file=import_file, setp=setp, log=log, warn=warn,
                            raw_dir=raw, scalar_param=scalar_param, vector_param=vector_param,
                            simple_material=simple_material, TEX=TEX, MATS=MATS)
        yield from ae_deko.build(deko_helpers)
        yield 10
        import ae_wiese  # Sommerwiese und Reagenzglas für den Spielstart (Rohdaten/Wiese)
        importlib.reload(ae_wiese)
        yield from ae_wiese.build(deko_helpers)
    except Exception as e:  # noqa: BLE001
        warn("ae_deko.py/ae_wiese.py fehlgeschlagen: %s" % e)
    try:
        import ae_ton  # Geräusche und Musik (Rohdaten/Ton)
        import importlib
        importlib.reload(ae_ton)
        yield from ae_ton.build(dict(import_file=import_file, setp=setp, log=log, warn=warn, raw_dir=raw))
    except Exception as e:  # noqa: BLE001
        warn("ae_ton.py fehlgeschlagen: %s" % e)
    yield 30

    # --- Szene ----------------------------------------------------------------------------------
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        les.load_level(LEVEL)
        for a in sub.get_all_level_actors():
            try:
                sub.destroy_actor(a)
            except Exception:  # noqa: BLE001
                pass
    else:
        les.new_level(LEVEL)
    yield 5

    # Terrarium (C++): Sand, Glas, Rahmen, Tisch und Ameisen baut es beim Start selbst
    terr_cls = getattr(unreal, "AntTerrarium", None)
    if terr_cls is None:
        warn("Klasse AntTerrarium nicht gefunden – wurde der C++-Teil gebaut? Spiel legt es beim Start selbst an.")
    else:
        spawn(terr_cls, V(0, 0, 0), None, "Terrarium")

    # Tisch nur fürs Editor-Bild (im Spiel baut AAntTerrarium den Tisch selbst mit): hier nichts extra.

    # --- Licht ------------------------------------------------------------------------------------
    # wie im Bildtest: Himmel = Zimmer-Foto, Fenster-Sonne von vorne links oben, Schreibtischlampe
    sky = spawn(unreal.SkyLight, V(0, 0, HEIGHT + 20), None, "Licht_Zimmer")
    sc = sky.light_component
    setp(sc, "mobility", unreal.ComponentMobility.MOVABLE)
    setp(sc, "real_time_capture", hdri is None)
    if hdri is not None:
        setp(sc, "source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        setp(sc, "cubemap", hdri)
    setp(sc, "intensity", 0.3)  # Zimmer schwach: Schatten bleiben zart gefüllt
    setp(sc, "light_color", unreal.Color(r=255, g=244, b=228, a=255))  # immer mit Namen: ohne ist die Reihenfolge b, g, r
    try:
        sc.recapture_sky()
    except Exception:  # noqa: BLE001
        pass
    if hdri is None:
        spawn(unreal.SkyAtmosphere, V(0, 0, 0), None, "Himmel")

    # Warme Nachmittagssonne von rechts vorn, 41 Grad hoch, wie draußen: klare Schatten auf Erde und Moos, von der anderen
    # Seite füllt die Lampe. In VERSION 67 bis 70 kam sie blau an, weil unreal.Color ohne Namen b, g, r erwartet.
    # Nacht und Rotlicht gleichen die Stärke aus (AntHabitatComponent).
    sun = spawn(unreal.DirectionalLight, V(0, 0, HEIGHT), unreal.MathLibrary.make_rot_from_x(V(0.45, -0.60, -0.66)), "Licht_Fenster")
    lc = sun.light_component
    # VERSION 80: Sonne stärker, Lampen schwächer (vorher 4,0 / 5,6 / 2,2): die Richtung wird klarer, die Helligkeit bleibt
    setp(lc, "intensity", 5.5)
    setp(lc, "light_source_angle", 1.0)  # fast wie die echte Sonne (0,5 Grad): bei 3 Grad blieb unter einer Ameise nur ein blasser Fleck (PC-Runde 23)
    setp(lc, "light_color", unreal.Color(r=255, g=229, b=196, a=255))  # etwa so warm wie die Lampe: dann bekommen Schatten keine eigene Farbe
    setp(lc, "mobility", unreal.ComponentMobility.MOVABLE)
    # Sehr kurze Schatten aus dem fertigen Bild (1,5 mm, vorher 8 mm: lose graue Flecken neben den Ameisen, PC-Runde 23): Halme, Steinchen und Füße stehen sonst ohne Schatten auf der Erde.
    # Gilt nur für die Sonne: Die Lampen rechnet MegaLights, dort fehlt das Gras in der Strahlen-Szene (ant.gras.strahlen 0).
    # 0,4 mm statt 1,5 mm: rund um ganze Tiere lagen in PC-Lauf 2 noch schwarze zackige Fetzen, so lang wie dieser Wert
    setp(lc, "contact_shadow_length", 0.04)
    setp(lc, "contact_shadow_length_in_ws", True)
    try:
        setp(lc, "atmosphere_sun_light", hdri is None)
    except Exception:  # noqa: BLE001
        pass

    # Vorne links über dem Terrarium. Bei höherem Becken rückt sie auch nach vorn, sonst bliebe die tiefe Erde dunkel.
    grow = HEIGHT - 18.0
    lamp_pos = V(-26.0 - grow, -14.0 - 0.4 * grow, 36.0 + 1.25 * grow)
    lamp_target = V(-DEPTH / 2, 0.0, SOIL * 0.6)  # Mitte der vorderen Scheibe, Nesthöhe
    lamp = spawn(unreal.SpotLight, lamp_pos, look(lamp_pos, lamp_target), "Licht_Lampe")
    pc = lamp.light_component
    setp(pc, "intensity_units", unreal.LightUnits.CANDELAS)
    dist_m = math.dist((lamp_pos.x, lamp_pos.y, lamp_pos.z), (lamp_target.x, lamp_target.y, lamp_target.z)) / 100.0
    setp(pc, "intensity", 4.5 * dist_m * dist_m)  # ~4,5 lx auf der Scheibe: mit der Sonne so hell wie vorher
    setp(pc, "outer_cone_angle", 38.0)
    setp(pc, "inner_cone_angle", 20.0)
    setp(pc, "source_radius", 3.5)  # Schreibtischlampe mit 7 cm Öffnung
    setp(pc, "soft_source_radius", 3.0)
    setp(pc, "attenuation_radius", 300.0)
    setp(pc, "temperature", 5100.0)
    setp(pc, "use_temperature", True)
    setp(pc, "mobility", unreal.ComponentMobility.MOVABLE)
    try:
        setp(pc, "allow_mega_lights", True)
    except Exception:  # noqa: BLE001
        pass

    # Zweite, schwache Lampe hinten rechts (Raumlicht): sonst ist die Erde von hinten und rechts fast schwarz.
    # Dimmt wie die Hauptlampe mit Tag/Nacht und Röntgen (AntHabitatComponent erkennt sie am Tag).
    back_pos = V(30.0 + grow, 22.0 + 0.4 * grow, 30.0 + 1.25 * grow)
    back_target = V(DEPTH / 2, 0.0, SOIL * 0.5)
    back = spawn(unreal.SpotLight, back_pos, look(back_pos, back_target), "Licht_Hinten")
    back.set_editor_property("tags", [unreal.Name("AE_Aufhellung")])
    bc = back.light_component
    setp(bc, "intensity_units", unreal.LightUnits.CANDELAS)
    back_m = math.dist((back_pos.x, back_pos.y, back_pos.z), (back_target.x, back_target.y, back_target.z)) / 100.0
    setp(bc, "intensity", 1.6 * back_m * back_m)  # ~1,6 lx: weniger als die Hälfte der Hauptlampe
    setp(bc, "outer_cone_angle", 40.0)
    setp(bc, "inner_cone_angle", 22.0)
    setp(bc, "source_radius", 8.0)  # große, weiche Fläche
    setp(bc, "soft_source_radius", 6.0)
    setp(bc, "attenuation_radius", 300.0)
    setp(bc, "temperature", 5100.0)
    setp(bc, "use_temperature", True)
    setp(bc, "mobility", unreal.ComponentMobility.MOVABLE)
    try:
        setp(bc, "allow_mega_lights", True)
    except Exception:  # noqa: BLE001
        pass

    if m_zimmer is not None:
        sphere = unreal.load_asset("/Engine/BasicShapes/Sphere")
        bg = spawn(unreal.StaticMeshActor, V(0, 0, 10), None, "Zimmer_Hintergrund")
        c = bg.static_mesh_component
        c.set_static_mesh(sphere)
        bg.set_actor_scale3d(V(60, 60, 60))
        c.set_material(0, m_zimmer)
        bg.set_editor_property("tags", [unreal.Name("AE_Zimmer")])  # Röntgen-Modus blendet ihn aus (AAntTerrarium::ApplyXRayLighting)
        for prop, val in (("cast_shadow", False), ("affect_dynamic_indirect_lighting", False),
                          ("affect_distance_field_lighting", False), ("visible_in_ray_tracing", False)):
            try:
                c.set_editor_property(prop, val)
            except Exception:  # noqa: BLE001
                pass

    # --- Nachbearbeitung -----------------------------------------------------------------------
    ppv = spawn(unreal.PostProcessVolume, V(0, 0, HEIGHT / 2), None, "Nachbearbeitung")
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
        ("auto_exposure_method", enum("AutoExposureMethod", "AEM_MANUAL")),
        ("auto_exposure_apply_physical_camera_exposure", False),
        ("auto_exposure_bias", 0.26),
        ("bloom_intensity", 0.3),
        ("vignette_intensity", 0.25),
        # Wie eine Kamera: Hauch von Korn und Farbsaum, etwas mehr Kontrast. Lichter und Schatten neutral: warm macht
        # nur die Sonne, sonst liegt ein gelbbrauner Schleier über allem (Prüfer 26.12.).
        # Der Film im Spielstart erbt diese Werte.
        ("film_grain_intensity", 0.08),
        ("scene_fringe_intensity", 0.15),
        ("color_contrast", unreal.Vector4(1.0, 1.0, 1.0, 1.10)),
        ("color_gain_shadows", unreal.Vector4(1.0, 1.0, 1.0, 1.0)),
        ("color_gain_highlights", unreal.Vector4(1.0, 1.0, 1.0, 1.0)),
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

    spawn(unreal.PlayerStart, V(-60, 0, 20), None, "Start")

    # Editor-Ansicht vor die vordere Scheibe
    try:
        cam = V(-2.9 * HEIGHT, 0.0, HEIGHT * 0.75)
        unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(cam, look(cam, V(0, 0, HEIGHT * 0.47)))
    except Exception:  # noqa: BLE001
        pass

    log("Szene steht, warte kurz und speichere dann …")
    yield 120
    les.save_current_level()
    EAL.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
    with open(done_marker(), "w", encoding="utf-8") as f:
        f.write("%d Szene aufgebaut\n" % VERSION)
    log("fertig: Szene %s gespeichert (Version %d)" % (LEVEL, VERSION))
    try:
        unreal.EditorDialog.show_message(
            "AntsEverywhere",
            "Die Szene ist aufgebaut und gespeichert.\n\n"
            "Oben auf 'Play' (grüner Pfeil) klicken: Das Terrarium startet, die Ameisen graben live.\n"
            "Bedienung: Maus ziehen = drehen, Mausrad = zoomen (zielt auf die Stelle unter dem Mauszeiger),\n"
            "Tasten 1-5 = Seiten und oben, H = Hilfe. Esc beendet das Spiel.",
            unreal.AppMsgType.OK)
    except Exception:  # noqa: BLE001  (ohne Editor gibt es keine Dialoge)
        pass
