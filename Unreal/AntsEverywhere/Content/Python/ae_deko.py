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

# Farbe je Satz: (dunkle Stücke, helle Stücke, Sättigung, Anteil brauner Stellen); Tools/Deko/bild.py liest dieselben Zahlen
TINT = {
    "rinde": ((0.42, 0.39, 0.36), (0.88, 0.82, 0.74), 0.50, 0.0),
    "zweig": ((0.55, 0.52, 0.48), (0.95, 0.90, 0.82), 0.50, 0.0),
    "moos": ((0.28, 0.43, 0.34), (0.76, 0.92, 0.70), 0.78, 0.40),
    "laub": ((0.48, 0.45, 0.35), (1.16, 1.08, 0.84), 0.85, 0.0),
    "wurzel": ((0.55, 0.50, 0.45), (1.10, 1.00, 0.88), 1.0, 0.0),
    "calathea": ((0.72, 0.80, 0.80), (1.05, 1.05, 0.95), 0.97, 0.30),
    "farn": ((0.60, 0.74, 0.70), (1.00, 1.05, 0.95), 0.85, 0.45),
    "klee": ((0.62, 0.74, 0.70), (0.98, 1.00, 0.90), 0.88, 0.30),
    "blattpflanze": ((0.85, 0.95, 0.95), (1.20, 1.20, 1.10), 0.90, 0.25),
    "trieb": ((0.72, 0.82, 0.80), (1.02, 1.05, 0.95), 0.95, 0.25),
    "stiel": ((0.80, 0.86, 0.84), (1.02, 1.02, 0.95), 0.88, 0.20),
}
LEAF = ("moos", "calathea", "farn", "klee", "blattpflanze", "trieb", "laub")
SETS = ("rinde", "zweig", "stiel", "wurzel") + LEAF
# Steine und Erdkrümel: kachelbares Foto (Mittelwert 0,35), dreiseitig projiziert, Farbe je Stück aus drei Stufen
# Pflanzen aus Tools/Deko/biotop_backen.py, voll deckend geschnitten: (Farbe wie TINT, Durchscheinen, Biegung im Wind, Flattern in cm)
PFLANZE = {
    "halm": (((0.44, 0.56, 0.31), (0.62, 0.73, 0.40), 0.90, 0.26), 0.62, 0.24, 0.070),
    "gras": (((0.48, 0.60, 0.36), (0.66, 0.78, 0.46), 0.90, 0.22), 0.66, 0.24, 0.060),
    "wedel": (((0.38, 0.45, 0.28), (0.66, 0.70, 0.41), 0.80, 0.34), 0.60, 0.12, 0.030),
    "kraut": (((0.42, 0.48, 0.28), (0.66, 0.70, 0.38), 0.84, 0.30), 0.52, 0.16, 0.030),
    "loewenzahn": (((0.54, 0.62, 0.34), (0.74, 0.80, 0.42), 0.88, 0.26), 0.9, 0.12, 0.040),
    "immergruen": (((0.52, 0.62, 0.50), (0.78, 0.86, 0.66), 0.92, 0.06), 0.8, 0.12, 0.040),
    "falllaub": (((0.72, 0.68, 0.60), (1.10, 1.02, 0.90), 1.0, 0.0), 0.55, 0.0, 0.012),   # trocken, liegt still
    "triebblatt": (((0.56, 0.66, 0.60), (0.80, 0.86, 0.72), 0.95, 0.15), 0.9, 0.0, 0.080),
    "kiefer": (((0.72, 0.92, 0.54), (1.02, 1.22, 0.70), 0.95, 0.08), 0.5, 0.16, 0.030),
    "tanne": (((0.60, 0.74, 0.56), (0.84, 0.98, 0.74), 0.95, 0.08), 0.4, 0.16, 0.030),
    "borke": (((0.68, 0.58, 0.48), (1.02, 0.86, 0.68), 0.90, 0.0), 0.0, 0.16, 0.030),
    "tannenholz": (((0.60, 0.58, 0.55), (0.90, 0.86, 0.80), 0.80, 0.0), 0.0, 0.16, 0.030),
}
# Größter Weg, den Wind und Scheibe einen Punkt schieben (cm, mit gut einem Viertel Reserve; nachgemessen mit Tools/Deko/weg.py).
# Um diesen Weg bläst Nanite jede Gruppe von Dreiecken auf, bevor es sie als verdeckt oder außerhalb des Bildes aussortiert.
# Mit 3 cm für alle blieb in Nahaufnahmen fast alles stehen, vor allem das Moos (100.000 Dreiecke je Polster).
WEG = {"halm": 3.1, "gras": 3.2, "wedel": 3.1, "kraut": 2.1, "loewenzahn": 1.6, "immergruen": 1.6,
       "kiefer": 1.0, "tanne": 1.0, "borke": 0.8, "tannenholz": 0.8, "polster": 0.6, "falllaub": 0.8}
FELS = {"fels1": (0.56, 0.64, 0.73), "fels2": (0.70, 0.72, 0.72), "wand": (0.62, 0.62, 0.62)}   # Felsen mit eigenem Foto: Tönung

STEIN = {  # Material: (Foto, Kachel in cm, dunkel, mittel, hell, Rauheit mindestens)
    "steine": ("T_Stein_hell", 3.4, (0.085, 0.070, 0.053), (0.140, 0.121, 0.095), (0.205, 0.186, 0.155), 0.55),
    "felsen": ("T_Stein_grau", 3.4, (0.13, 0.13, 0.13), (0.27, 0.26, 0.24), (0.46, 0.44, 0.40), 0.55),
    "krume": ("T_Erde", 1.6, (0.045, 0.033, 0.022), (0.061, 0.044, 0.028), (0.080, 0.057, 0.035), 0.85),
}
# Felsstufe und Kiesel am Bach: Foto wie "felsen", dunkler und wärmer, damit sie zu den Felsen der Deko passen (bild.py mitziehen)
# Echte Scans mit scharfem eigenem Foto: Tönung, Sättigung, Moos (0..1 auf den Oberseiten)
SCAN = {"fels3": ((0.500, 0.505, 0.490), 0.26, 0.60), "fels4": ((0.440, 0.450, 0.440), 0.38, 0.45), "stamm": ((0.62, 0.60, 0.56), 0.90, 0.85)}
BACHFELS = ("T_Stein_grau", 3.4, (0.088, 0.080, 0.067), (0.125, 0.114, 0.095), (0.175, 0.160, 0.133), 0.55)
# Flüssigkeit: (Schalenstein, Radius, Tiefe in cm, Lichtschluck je cm rot/grün/blau, Wellen, Schlamm am Grund)
WASSER = {
    "wasser": ("felsen", 0.72, 0.32, (0.80, 0.50, 0.74), 0.022, 0.8),
    "zucker": ("steine", 0.31, 0.20, (0.35, 1.5, 6.0), 0.006, 0.0),
}

# Breite eines Bildpunkts in cm für das, was Nanite zeichnet. Nanite rechnet Materialien als Compute-Shader: PIXELSHADER ist
# dort 0 und ddx/fwidth gibt es nicht, darum aus der Entfernung (Kamera 40 Grad, 1920 Bildpunkte, etwas Reserve für Schräges).
PIXEL_HLSL = r"""
#if RAYHITGROUPSHADER
float kPixel = 1.0;
#else
float kPixel = max(Tiefe, 0.0) * 0.00055;
#endif
"""

# Baustein für Erde (M_Sand in ae_aufbau.py) und Krümel, eingesetzt an der Zeile //KOERNCHEN. Braucht P (cm), n und
# kPixel (cm je Bildpunkt).
KOERNCHEN_HLSL = r"""
// Feinste Lage für die Sicht auf Ameisenhöhe, wo die Fotos schon unscharf sind: rauer Grund und darauf verstreute
// Krümelchen von 0,05 bis 0,15 mm. Gerechnet wird nur, wo sie mehrere Bildpunkte groß sind.
float3 kHang = float3(0.0, 0.0, 0.0);  // kippt die Normale
float kFarbe = 1.0, kSpalt = 1.0, kNah = 0.0;
kNah = saturate(1.35 - 280.0 * kPixel);
BRANCH if (kNah > 0.0)
{
	// Rauer Grund: drei Stufen Rauschen mit Steigung
	float kRau = 0.0, kStaerke = 0.5, kFreq = 130.0;
	float3 kSteig = kHang;
	for (int kj = 0; kj < 3; kj++)
	{
		float3 kp = P * kFreq + 311.0 + 17.0 * kStaerke, ka = floor(kp), kb = kp - ka, ku = kb * kb * (3.0 - 2.0 * kb), kd = 6.0 * kb * (1.0 - kb);
		for (int ke = 0; ke < 8; ke++)
		{
			float3 kc = float3(ke & 1, (ke >> 1) & 1, (ke >> 2) & 1), kh = frac((ka + kc) * float3(0.1031, 0.1030, 0.0973));
			kh += dot(kh, kh.yzx + 33.33);
			float kw = frac((kh.x + kh.y) * kh.z) * kStaerke;
			float3 kg = lerp(1.0 - ku, ku, kc), kv = kd * (2.0 * kc - 1.0);
			kRau += kw * kg.x * kg.y * kg.z;
			kSteig += kw * float3(kv.x * kg.y * kg.z, kg.x * kv.y * kg.z, kg.x * kg.y * kv.z);
		}
		kFreq *= 2.3; kStaerke *= 0.62;
	}
	// Krümelchen: in gut der Hälfte der Zellen eines, verschieden groß, vom Rauschen verbeult
	float3 kq = P * 62.0 + 400.0 + 0.30 * kSteig, ki = floor(kq), kf = kq - ki, kZu = kHang;
	float kBest = 0.0, kRand = 9.0, kTon = 0.5;
	for (int kz = -1; kz <= 1; kz++) for (int ky = -1; ky <= 1; ky++) for (int kx = -1; kx <= 1; kx++)
	{
		float3 ko = float3(kx, ky, kz), kh = frac((ki + ko) * float3(0.1031, 0.1030, 0.0973));
		kh += dot(kh, kh.yxz + 33.33);
		kh = frac((kh.xxy + kh.yxx) * kh.zyx);
		float kGross = frac(kh.x * 17.3 + kh.z * 5.1);
		if (kGross < 0.42) continue;
		kGross = 0.10 + 0.62 * (kGross - 0.42) * (kGross - 0.42) / 0.34 + 0.10 * kh.y;
		float3 kr = ko + 0.1 + 0.8 * kh - kf;
		kr *= 0.65 + 0.75 * kh.zxy;            // kantig und länglich statt kreisrund
		float kl = lerp(length(kr), 0.72 * (abs(kr.x + 0.4 * kr.y) + abs(kr.y - 0.4 * kr.z) + abs(kr.z + 0.4 * kr.x)), kh.x) / kGross;
		kRand = min(kRand, kl);
		if (1.0 - kl > kBest) { kBest = 1.0 - kl; kZu = kr / kGross; kTon = kh.y; }
	}
	float kKorn = smoothstep(0.0, 0.14, kBest);
	kSpalt = lerp(lerp(0.55, 1.0, smoothstep(1.0, 1.5, kRand)), 1.0, kKorn);   // Schatten rings um jedes Krümelchen
	kHang = -kZu * kKorn * 1.15 - kSteig * 0.42;
	kHang -= n * dot(kHang, n);
	kFarbe = lerp(1.0, kSpalt * (0.62 + 0.80 * kRau) * lerp(0.98, 0.68 + 0.62 * kTon, kKorn), kNah);
	kSpalt = lerp(1.0, kSpalt, kNah);
	kHang *= kNah;
}
"""

STEIN_HLSL = r"""
//PIXEL
// Fotostufe passend zur Entfernung, sonst flimmern ferne Steine (im Compute-Shader wählt die Grafikkarte sie nicht selbst)
float lodQ = max(log2(kPixel * Texel / Kachel) - 0.5, 0.0), lodF = max(log2(kPixel * Texel / Kachel * Fein) - 0.5, 0.0);
#define BTS(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, lodQ)
#define BTF(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, lodF)
// Dreiseitige Projektion in cm: keine Nähte, kein Verzerren, gleiche Körnung auf Kies und Felsen
float3 n = normalize(N);
float Zu = Zufall >= 3.5 ? frac(Zufall * 0.01371) : Zufall >= 1.0 ? Zufall - 1.0 : Zufall;
float3 w = pow(abs(n), 5.0); w /= max(w.x + w.y + w.z, 1e-5);
float3 q = P / Kachel + Zu * float3(5.3, 7.1, 3.7);
float3 f = q * Fein + float3(0.31, 0.77, 0.13);
float3 big = BTS(Foto, q.yz).rgb * w.x + BTS(Foto, q.xz).rgb * w.y + BTS(Foto, q.xy).rgb * w.z;
float3 fine = BTF(Foto, f.yz).rgb * w.x + BTF(Foto, f.xz).rgb * w.y + BTF(Foto, f.xy).rgb * w.z;
float3 mask = BTS(Maske, q.yz).rgb * w.x + BTS(Maske, q.xz).rgb * w.y + BTS(Maske, q.xy).rgb * w.z;
float2 bX = (BTS(Relief, q.yz).xy * 2.0 - 1.0) + 0.8 * (BTF(Relief, f.yz).xy * 2.0 - 1.0);
float2 bY = (BTS(Relief, q.xz).xy * 2.0 - 1.0) + 0.8 * (BTF(Relief, f.xz).xy * 2.0 - 1.0);
float2 bZ = (BTS(Relief, q.xy).xy * 2.0 - 1.0) + 0.8 * (BTF(Relief, f.xy).xy * 2.0 - 1.0);
// Bild-rechts = erste Achse, Bild-oben = minus zweite Achse; Relief kippt die Normale der Form
float3 g = float3(0.0, bX.x, -bX.y) * w.x + float3(bY.x, 0.0, -bY.y) * w.y + float3(bZ.x, -bZ.y, 0.0) * w.z;
// Erdkrümel und die Erde am Fuß der Steine: feinste Körnchen wie im Boden, auf Stein schwächer
float erde = Fein > 6.0 ? 1.0 : 1.0 - saturate(Sauber.r);
//KOERNCHEN
g = g * lerp(1.0, 0.6, erde * kNah) + lerp(0.55, 2.0, erde) * kHang;    // das Foto ist hier schon weich, die Körnchen führen
mask.r *= lerp(1.0, 0.5 + 0.5 * kSpalt, erde);
NormalWS = normalize(n + 0.75 * (g - n * dot(g, n)));
float3 col = Zu < 0.5 ? lerp(Dunkel, Mittel, Zu * 2.0) : lerp(Mittel, Hell, Zu * 2.0 - 1.0);
//UNTEN
col *= big / 0.35 * lerp(1.0, fine / 0.35, 0.6);
col = lerp(float3(0.064, 0.050, 0.038) * fine / 0.35, col, saturate(Sauber.r)); // am Fuß klebt Erde
col *= lerp(1.0, lerp(0.72 + 0.30 * kFarbe, kFarbe * kFarbe * 0.95, erde), kNah);   // Stein: feine Grübchen und Staub, sonst glatt wie Porzellan
float nass = max(1.0 - saturate(Sauber.g), Zufall >= 1.0 && Zufall < 3.5 ? saturate(1.25 - 0.5 * fine.g / 0.35) : 0.0); // benetzter Rand der Schalen, Steine im Bach (Zufall + 1): dunkel und glänzend
col *= lerp(1.0, 0.21, nass) * lerp(1.0, 0.75 + 0.25 * col / max(max(col.r, col.g), max(col.b, 1e-3)), nass);
Rough = lerp(clamp(mask.g, RauMin, 1.0), 0.13 + 0.10 * fine.g / 0.35, nass);
NormalWS = normalize(lerp(NormalWS, n, 0.72 * nass)); // der Wasserfilm füllt die Poren: zusammenhängender Glanz statt Krümel
AO = mask.r;
#undef BTS
#undef BTF
return col;
"""

WASSER_HLSL = r"""
// Klares Wasser ohne Durchsichtigkeit: Der Blick wird an der Oberfläche gebrochen, trifft in der gerechneten Mulde auf
// den Stein und verliert unterwegs Farbe. Deckend gezeichnet, darum volle Spiegelung und Schatten von Lumen.
float3 V = normalize(Blick);
float3 n = normalize(N);
if (n.z < 0.0) n = -n;
// Ganz flache Wellen: das Spiegelbild von Lampe und Fenster verzieht sich, statt wie auf Glas zu liegen
float2 k1 = P.xy * 5.1, k2 = P.yx * 8.3 + 1.7;
n = normalize(n + Welle * float3(sin(k1.x + 1.3 * sin(k1.y * 0.7)) + 0.6 * sin(k2.x + k2.y), cos(k1.y + 1.1 * sin(k1.x * 0.8)) + 0.6 * cos(k2.x - k2.y), 0.0));
NormalWS = n;
float3 T = refract(-V, n, 1.0 / 1.33);
if (dot(T, T) < 0.01 || T.z > -0.05) T = float3(0.0, 0.0, -1.0);
float3 rel = float3(P.xy - Mitte.xy, 0.0);
float3 q = rel;
float hit = 0.0, davor = 0.0;
for (int i = 0; i < 24; i++)
{
	float r2 = saturate(dot(q.xy, q.xy) / (Radius * Radius));
	if (q.z <= -Tiefe * (1.0 - r2 * r2)) break;
	davor = hit;
	hit += Tiefe / 12.0;
	q = rel + T * hit;
}
// genau auf den Grund: ohne das springt das Bild am Rand in Stufen
for (int b = 0; b < 6; b++)
{
	float m = 0.5 * (davor + hit);
	q = rel + T * m;
	float r2 = saturate(dot(q.xy, q.xy) / (Radius * Radius));
	if (q.z <= -Tiefe * (1.0 - r2 * r2)) hit = m; else davor = m;
}
q = rel + T * hit;
float rr = saturate(dot(q.xy, q.xy) / (Radius * Radius));
float3 bn = normalize(float3(q.xy / Radius * 4.0 * rr * Tiefe / Radius, 1.0) * float3(-1.0, -1.0, 1.0));
float3 wq = (Mitte + q) / 3.4 + 0.5 * float3(5.3, 7.1, 3.7);
float3 w = pow(abs(bn) + 1e-3, 8.0); w /= max(w.x + w.y + w.z, 1e-5);
// Bildschärfe aus dem Abstand der Kamera statt aus Nachbarpunkten (die springen an Kanten im Wasser)
float mip = log2(max(1.0, 0.7 * distance(Kamera, P)));
float3 foto = Texture2DSampleLevel(Foto, FotoSampler, wq.yz, mip).rgb * w.x + Texture2DSampleLevel(Foto, FotoSampler, wq.xz, mip).rgb * w.y + Texture2DSampleLevel(Foto, FotoSampler, wq.xy, mip).rgb * w.z;
float3 stein = lerp(foto / 0.35, 1.0, Schlamm > 0.0 ? 0.15 : 0.5) * Mittel; // glatt geschliffene Mulde: ruhiger als außen
// Feiner Schlamm sammelt sich in der Mitte am Grund
float schlamm = Schlamm * smoothstep(-0.30, -1.05, q.z / Tiefe + 0.28 * (foto.g / 0.35 - 1.0));
stein = lerp(stein, float3(0.095, 0.070, 0.040) * lerp(1.0, foto.g / 0.35, 0.5), schlamm);
// Lichtnetz auf dem Grund: die Wellen bündeln das Lampenlicht
float2 c1 = q.xy * 13.0 + 0.9 * sin(q.yx * 9.0 + float2(0.4, 2.1)), c2 = q.yx * 17.0 + 1.1 * sin(q.xy * 11.0 + float2(3.0, 1.2));
float netz = pow(1.0 - abs(sin(c1.x) * cos(c1.y)), 6.0) + pow(1.0 - abs(sin(c2.x) * cos(c2.y)), 6.0);
stein *= 0.85 + 0.35 * netz * saturate(Welle * 40.0);
// Licht fällt durch die Tiefe hinein und denselben Weg heraus; nasser Stein ist dunkler
float weg = hit + max(0.0, -q.z);
float3 bild = stein * 0.55 * lerp(0.5, 1.0, saturate(bn.z)) * exp(-Schluck * weg);
// Auf dem Wasser treibt immer etwas: Staub und Pollen, zum Rand hin mehr; im Zuckerwasser kleine Blasen am Rand.
// Erst der Schatten am Grund (l = 0), dann die Teilchen selbst (l = 1)
Rough = 0.03;
for (int l = 0; l < 2; l++)
{
	float2 u = (l == 0 ? q.xy + float2(0.02, 0.012) : rel.xy) * (Schlamm > 0.0 ? 13.0 : 24.0);
	float2 zelle = floor(u), f = frac(u) - 0.5;
	float3 z = frac(sin(float3(dot(zelle, float2(127.1, 311.7)), dot(zelle, float2(269.5, 183.3)), dot(zelle, float2(419.2, 371.9)))) * 43758.5453);
	float rand = length(zelle + 0.5) / (Radius * (Schlamm > 0.0 ? 13.0 : 24.0));
	if (z.x > (Schlamm > 0.0 ? 0.05 + 0.40 * pow(saturate(rand), 6.0) : 0.55 * smoothstep(0.80, 0.93, rand)) || rand > 0.96) continue;
	f -= (z.yz - 0.5) * 0.5;
	float dreh = z.y * 40.0, gross = lerp(0.05, 0.19, z.z * z.z * z.z);
	f = float2(f.x * cos(dreh) + f.y * sin(dreh), (f.y * cos(dreh) - f.x * sin(dreh)) * (Schlamm > 0.0 ? 1.0 + 2.0 * z.y : 1.0));
	float d = length(f) / (Schlamm > 0.0 ? gross : 0.08 + 1.1 * gross);
	if (l == 0) bild *= 1.0 - (Schlamm > 0.0 ? 0.45 : 0.22) * smoothstep(1.7, 0.4, d);
	else if (Schlamm > 0.0)
	{
		float da = smoothstep(1.15, 0.85, d);
		bild = lerp(bild, lerp(float3(0.10, 0.07, 0.04), float3(0.42, 0.34, 0.18), z.y), da);
		Rough = lerp(Rough, 0.8, da);
	}
	else if (d < 1.0)
	{   // Blase: gewölbte Haut spiegelt, der Rand ist dunkel
		float2 dir = f / max(length(f), 1e-4);
		n = normalize(float3(dir * d * 1.1, 1.0));
		NormalWS = n;
		bild *= lerp(1.15, 0.45, smoothstep(0.55, 0.95, d));
	}
}
return bild;
"""

# Bach: wie WASSER_HLSL deckend gezeichnet, der Blick wird gebrochen und trifft auf ein gerechnetes Bett aus runden Kieseln.
# Tief = (Tiefe cm, Abstand zum Ufer cm, negativ im Wasser), Fluss = Strömung cm/s, Fall = hier trifft der Wasserfall auf (cm).
BACH_HLSL = r"""
float3 V = normalize(Blick);
float3 n = normalize(N);
if (n.z < 0.0) n = -n;
float v = length(Fluss);
// Wellen treiben mit der Strömung: zwei versetzte Durchläufe, die sich überblenden, sonst zieht es sich in die Länge
float2 g = 0.0;
float zug = saturate(v / 1.0);
float2 e1 = Fluss / max(v, 1e-3), q1 = float2(-e1.y, e1.x);
for (int ph = 0; ph < 2; ph++)
{
	float t = frac(Zeit * 0.4 + 0.5 * ph), w = 1.0 - abs(2.0 * t - 1.0);
	float2 p = P.xy - Fluss * ((t - 0.5) * 2.5) + 3.7 * ph;
	float f = 4.3, a = 0.5;
	for (int k = 0; k < 6; k++)
	{
		float2 d = float2(cos(a), sin(a)), q = float2(-d.y, d.x);
		// Strömung zieht die Wellen in Fließrichtung lang: Kämme quer dazu bleiben schwächer
		float quer = abs(dot(d, q1));
		g += w * d * lerp(1.0, 0.25 + 1.5 * quer * quer, zug) * cos(dot(d, p) * f + lerp(0.8, 1.6, zug) * sin(dot(q, p) * f * 0.57 + 2.0 * k) + Zeit * 1.1 * sqrt(f)) / (1.0 + lerp(0.75, 0.30, zug) * float(k));
		a += 2.4; f *= 1.47;
	}
}
float kamm = smoothstep(1.1, 2.6, length(g)) * saturate(1.6 * zug); // steile Wellen im schnellen Stück brechen
g *= 0.060 + 0.105 * zug; // auch im ruhigen Stück so bewegt, dass sich ein Fenster nicht als heller Fleck spiegelt, sondern in Glitzern zerfällt
// Ringe vom Wasserfall: Wo ein Rinnsal eintaucht (Orte aus felsfall.py, "Aufprall"), laufen feine Wellen nach außen und überlagern sich
float fern = 9.0, ringe = 0.0, blink = 0.0;
for (int ri = 0; ri < 4; ri++)
{
	float2 herd = Fall.xy + (ri == 0 ? float2(0.15, -0.74) : ri == 1 ? float2(0.13, -0.40) : ri == 2 ? float2(0.02, 0.34) : float2(0.03, 0.70));
	float2 weg2 = P.xy - herd;
	float l2 = max(length(weg2), 0.02), dick2 = l2 * (1.0 + 0.10 * sin(3.0 * atan2(weg2.y, weg2.x) + 2.0 * float(ri)));
	fern = min(fern, length(weg2 * float2(1.15, 0.62))); // der Schaum liegt als Saum am Fuß, breiter als tief
	// Zwei der vier Stellen führen, sonst löschen sich die Ringe gegenseitig aus und es bleibt Gekräusel
	float kraft = ri == 0 || ri == 3 ? 1.0 : 0.25, w1 = dick2 * 21.0 - Zeit * 12.0 + 2.1 * float(ri), w2 = dick2 * 12.0 - Zeit * 8.0 + 4.0 * float(ri);
	g += weg2 / l2 * kraft * (cos(w1) * 0.24 * exp(-l2 / 0.80) + cos(w2) * 0.15 * exp(-l2 / 1.8));
	// Jeder Wellenkamm sammelt das Licht auf dem Grund, jedes Tal nimmt es weg: So bleiben die Ringe auch ohne Spiegelung zu sehen
	blink += kraft * pow(saturate(0.5 + 0.5 * sin(w1 + 0.6)), 7.0) * exp(-l2 / 0.75) * smoothstep(0.10, 0.25, l2) * saturate(0.35 + 0.65 * dot(weg2 / l2, normalize(float2(0.45, -0.9))));
	ringe += kraft * (sin(w1) * exp(-l2 / 0.80) + 0.8 * sin(w2) * exp(-l2 / 1.8));
}
g *= smoothstep(0.02, 0.16, Tief.x); // am Rand bleibt ein glatter nasser Film
n = normalize(n + float3(-g, 0.0));
NormalWS = n;
float3 T = refract(-V, n, 1.0 / 1.33);
if (dot(T, T) < 0.01 || T.z > -0.15) T = normalize(float3(T.xy, -0.15));
T.xy *= 0.7; // etwas flacherer Blick ins Bett: sonst ziehen sich die Kiesel, wo der Grund am Ufer schräg ansteigt
// Strahl bis auf die Kiesel (Höhe über dem Grund, höchstens 0,8 der Tiefe). Unterwegs zählen nur die größeren Kiesel, der feine
// Splitt dazwischen kommt einmal am Ende dazu (18 Zellen je Schritt kosteten nah am Bach zu viele Bilder je Sekunde).
float abstand = distance(Kamera, P);
int schritte = abstand > 28.0 ? 4 : 7;
float tiefe = max(Tief.x, 0.004), schritt = tiefe / (float(schritte) - 1.5) / -T.z, hit = 0.0, stein = 0.0, hoch = 0.0;
float3 bn = float3(0.0, 0.0, 1.0);
float2 q0 = P.xy;
bool fertig = false;
for (int i = 0; i <= schritte; i++)
{
	bool splitt = fertig || i == schritte;
	q0 = P.xy + T.xy * hit;
	if (!splitt) { hoch = 0.0; stein = 0.0; bn = float3(0.0, 0.0, 1.0); }
	float kachel = splitt ? 0.095 : 0.27;
	float2 u = q0 / kachel + 0.35 * sin(q0.yx * 2.3) + (splitt ? 5.3 : 0.0);
	for (int jj = 0; jj < 9; jj++)
	{
		float2 c = floor(u) + float2(jj % 3 - 1, jj / 3 - 1);
		float3 r = frac(sin(float3(dot(c, float2(127.1, 311.7)), dot(c, float2(269.5, 183.3)), dot(c, float2(419.2, 371.9)))) * 43758.5453);
		if (!splitt && r.y > 0.72) continue;
		float2 d = u - c - 0.15 - 0.7 * r.xy;
		float gross = splitt ? lerp(0.40, 0.75, r.z) : lerp(0.30, 0.78, r.z * r.z);
		if (dot(d, d) > 1.8 * gross * gross) continue;
		float dc = cos(r.x * 26.0), ds = sin(r.x * 26.0);
		d = float2(d.x * dc + d.y * ds, (d.y * dc - d.x * ds) * (1.0 + 0.7 * r.y)) / gross;
		// nicht ganz rund: jeder Stein ist anders verbeult (drei Beulen: Sinus und Kosinus des dreifachen Winkels)
		float2 e = d / max(length(d), 1e-4);
		float l = dot(d, d) * (1.0 + 0.28 * ((3.0 * e.y - 4.0 * e.y * e.y * e.y) * cos(40.0 * r.z) + (4.0 * e.x * e.x * e.x - 3.0 * e.x) * sin(40.0 * r.z)) + 0.12 * sin(5.0 * d.x + 60.0 * r.x));
		float h = l < 1.0 ? pow(1.0 - l, 0.6) * gross * kachel * 0.55 : 0.0;
		if (h > hoch) { hoch = h; stein = r.x + 0.001; bn = normalize(float3((d.x * dc - d.y * ds) * 0.9, (d.y * dc + d.x * ds) * 0.9, 1.05 - 0.75 * l)); }
	}
	if (splitt) break;
	float z = T.z * hit, boden = -tiefe + min(hoch, 0.8 * tiefe);
	if (z <= boden || i == schritte - 1) { fertig = true; continue; }
	hit += min(schritt, max(0.35 * schritt, (z - boden) / -T.z));
}
float2 wq = q0 / 3.4 + 0.5 * float2(5.3, 7.1);
float mip = log2(max(1.0, 0.7 * abstand));
float foto = Texture2DSampleLevel(Foto, FotoSampler, wq, mip).g / 0.35, fein = Texture2DSampleLevel(Foto, FotoSampler, wq * 4.7, mip + 2.2).g / 0.35;
// nasse Kiesel: braun, grau, einzelne helle; dazwischen dunkler Schlamm
float3 kiesel = stein < 0.50 ? float3(0.118, 0.080, 0.046) : stein < 0.92 ? float3(0.088, 0.078, 0.062) : float3(0.200, 0.168, 0.118);
kiesel *= 0.65 + 0.7 * frac(stein * 37.0);
// Sand und Feinkies liegen zwischen den Kieseln und decken die flachen halb zu
float sand = Texture2DSampleLevel(Foto, FotoSampler, q0 / 0.9 + 0.37, mip).g / 0.35;
float3 schlamm = float3(0.066, 0.045, 0.026) * lerp(1.0, sand * sand, 0.7);
float3 grund = lerp(schlamm, kiesel, stein > 0.0 ? smoothstep(0.012, 0.030, hoch + 0.010 * (sand - 1.0)) : 0.0) * lerp(foto, 1.0, 0.35) * lerp(fein, 1.0, 0.5);
grund *= 0.30 + 0.95 * saturate(dot(bn, float3(-0.30, -0.42, 0.856))) * lerp(0.45, 1.0, saturate(hoch / 0.04)); // Lampe steht links vorn
// am Rand läuft das Bett in die nasse Erde des Ufers aus; einzelne Kiesel bleiben bis zuletzt liegen
grund = lerp(grund, schlamm * lerp(0.55, 1.0, fein) * lerp(0.6, 1.0, foto), smoothstep(-0.085, 0.0, Tief.y + 0.07 * (sand - 1.0) + 0.03 * sin(P.x * 9.0 + 2.0 * sin(P.y * 7.0)) - 1.6 * hoch));
// grüner Belag, wo das Wasser steht
grund = lerp(grund, float3(0.050, 0.052, 0.024) * foto, 0.30 * saturate(1.0 - v / 0.5) * smoothstep(0.7, 1.5, foto + 0.5 * sin(q0.x * 1.7) * sin(q0.y * 1.3)));
// Lichtnetz: dieselben Wellen bündeln das Lampenlicht
float2 c1 = q0 * 9.0 + 1.1 * sin(q0.yx * 6.0 + Zeit * float2(1.1, 0.8)), c2 = q0.yx * 12.0 + 1.2 * sin(q0.xy * 7.0 - Zeit * float2(0.7, 1.3));
float netz = pow(1.0 - abs(sin(c1.x) * cos(c1.y)), 6.0) + pow(1.0 - abs(sin(c2.x) * cos(c2.y)), 6.0);
// Nah am Fall zerstreuen die Ringe das Lichtnetz
grund *= 0.74 + 0.85 * netz * saturate(tiefe / 0.08) * smoothstep(0.15, 1.1, fern);
grund *= 1.0 + 0.72 * clamp(ringe, -1.0, 1.4) * smoothstep(0.02, 0.16, Tief.x);
float weg = hit + tiefe;
// Tiefe: Rot geht zuerst verloren, das Wasser selbst ist leicht olivbraun. In der Mitte des Tümpels verschwindet der Grund.
float3 durch = exp(-Schluck * weg);
durch *= lerp(1.0, 0.66, smoothstep(0.10, 0.50, Tief.x)); // im tiefen Becken kommt weniger Licht am Grund an als am flachen Ufer
float3 bild = (0.80 * grund * durch + float3(0.013, 0.015, 0.009) * (1.0 - durch.g)) * (1.0 - 0.9 * pow(1.0 - saturate(dot(n, V)), 5.0));
Rough = 0.025;
// Bei ganz flachem Blick spiegelt Wasser fast alles. Im Spiel ist das nur der grelle Himmel, davor fehlen Halme und Stämme im Spiegelbild:
// Der Bach lag weiß wie Papier in der Startansicht (Runde 26). Darum spiegelt er dort nur gut ein Drittel
Glanz = lerp(0.21, 0.09, smoothstep(0.45, 0.12, saturate(V.z)));
// Uferlinie: Der Wasserfilm wird zu nasser Erde, matt schimmernd und dunkel, ohne die Kante der Fläche im Glanz zu zeigen
float land = smoothstep(-0.045, 0.02, Tief.y + 0.05 * (sand - 1.0) + 0.02 * sin(P.x * 17.0 + 3.0 * sin(P.y * 13.0)));
NormalWS = normalize(lerp(n, float3(0.25 * (foto - 1.0), 0.25 * (sand - 1.0), 1.0), 0.9 * land));
Rough = lerp(Rough, 0.42, land);
bild *= lerp(1.0, 0.62, land);
// Am Ufer zieht sich das Wasser knapp 1 mm hoch: Die schräge Fläche fängt als feine Linie Himmelslicht
float2 hang = float2(ddx(Tief.y), ddy(Tief.y));
float saumU = smoothstep(-0.085, -0.055, Tief.y) * smoothstep(-0.020, -0.045, Tief.y) * (0.55 + 0.45 * sin(P.x * 5.0 + 2.0 * sin(P.y * 4.0)));
float3 hoch3 = ddx(P) * hang.x + ddy(P) * hang.y;
NormalWS = normalize(NormalWS - float3(hoch3.xy / max(length(hoch3.xy), 1e-5), 0.0) * 0.45 * saumU);
bild *= 1.0 - 0.25 * saumU;
// Blasen, wo die Rinnsale eintauchen: durchsichtige Kuppen mit hellem Rand in zwei Größen. Dicht am Fall liegen sie als Floß
// zusammen, weiter weg treiben einzelne und platzen.
float buch = 0.5 + 0.5 * sin(P.y * 11.0 + 2.0 * sin(P.x * 7.0 + Zeit * 0.7)) * sin(P.x * 13.0 - Zeit * 0.9 + 1.7 * sin(P.y * 5.0));
fern *= 0.65 + 0.85 * buch;
float viel = 0.95 * exp(-fern * fern / 0.030) + 0.07 * exp(-fern / 0.30);
if (viel > 0.004)
{
	for (int bi = 0; bi < 18; bi++)
	{
		bool gross2 = bi < 9;
		float zelle = gross2 ? 0.115 : 0.052;
		float2 b0 = (P.xy - Fluss * 0.10 * sin(Zeit * 1.3) + 0.010 * sin(P.yx * 21.0 + Zeit * 3.0)) / zelle, bz = floor(b0) + float2(float((bi % 9) % 3 - 1), float((bi % 9) / 3 - 1));
		float3 z1 = frac(sin(float3(dot(bz, float2(127.1, 311.7)), dot(bz, float2(269.5, 183.3)), dot(bz, float2(419.2, 371.9)))) * 43758.5453);
		float uhr = Zeit * (0.35 + 0.5 * z1.x) + 9.0 * z1.y, leben = frac(uhr), los = frac(z1.z * 7.31 + floor(uhr) * 0.618);
		if (los > viel * (gross2 ? 0.75 : 1.0)) continue;
		float2 bd = (b0 - bz - 0.2 - 0.6 * z1.xy) / (lerp(0.22, 0.52, z1.z * z1.z) * smoothstep(0.0, 0.12, leben));
		float bl = dot(bd, bd);
		if (bl > 1.0 || leben > 0.96) continue;
		float saum = smoothstep(0.50, 0.97, bl);
		bild = lerp(bild * 1.05 + 0.012, float3(0.42, 0.45, 0.45), 0.30 * (0.25 + 0.75 * z1.x * z1.x) * saum * smoothstep(1.0, 0.97, bl));
		NormalWS = normalize(float3(bd * 0.85, sqrt(max(1.0 - 0.72 * bl, 0.05))));
		float2 fleck = bd - float2(-0.38, 0.26); // Fenster zum Himmel auf der Kuppe
		bild += 0.55 * (0.2 + 0.8 * z1.y) * exp(-dot(fleck, fleck) / 0.018);
	}
	// feinster Schaum zwischen den Blasen, nur direkt am Fall
	float sg = Texture2DSampleLevel(Foto, FotoSampler, P.xy * 1.7 + Zeit * float2(-0.20, 0.03) + 0.02 * sin(P.yx * 17.0 + Zeit * 4.0), mip + 1.0).g / 0.35;
	float schaum = smoothstep(0.60, 1.45, 0.95 * exp(-fern * fern / 0.030) + 0.65 * (sg - 1.0));
	bild = lerp(bild, float3(0.38, 0.405, 0.405) * (0.65 + 0.35 * sg), 0.30 * schaum);
	Rough = lerp(Rough, 0.30, 0.5 * schaum);
}
// kleine Schnellen: wo das Wasser flach und schnell läuft, stehen feine helle Kämme
bild += float3(0.115, 0.125, 0.13) * min(blink, 1.0) * smoothstep(0.03, 0.12, Tief.x); // Kämme der Ringe fangen Himmelslicht
float schnelle = 0.18 * kamm * smoothstep(0.75, 1.45, Texture2DSampleLevel(Foto, FotoSampler, P.xy * 1.25 - Fluss * (frac(Zeit * 0.5) * 0.5), mip + 1.0).g / 0.35) * smoothstep(0.03, 0.10, Tief.x);
bild = lerp(bild, float3(0.30, 0.32, 0.32), schnelle);
return bild;
"""

# Wasserfall: dünner Film und Strahl. UV = (quer cm, Weg nach unten cm).
FALL_HLSL = r"""
// Kleiner Wasserfall als Wasserkörper (Tools/Deko/wasserkoerper.py): klares Wasser in runden Rinnsalen, das bricht, was dahinter liegt.
// Weiß ist nur, wo Luft darin ist. Uv = (quer cm, Laufzeit in 1/12 s). Eckenfarbe: R = Rand (0 = läuft am Fels aus), G = Luft, B = Dicke / 0,3 cm.
struct FFallRauschen
{
	float H(float2 p) { float3 q = frac(p.xyx * float3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
	float R(float2 p)
	{
		float2 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(H(i), H(i + float2(1.0, 0.0)), f.x), lerp(H(i + float2(0.0, 1.0)), H(i + float2(1.0, 1.0)), f.x), f.y);
	}
	// Längsfalten: viel feiner quer als längs, sonst steht das fallende Wasser voller Querstreifen
	float W(float2 p) { return 0.58 * R(p * float2(15.0, 0.9)) + 0.42 * R(p * float2(38.0, 2.0) + 7.0); }
	// Blasen: Kuppen in zufällig versetzten Zellen. xy = Neigung, z = Rand der Blase, w = Fläche
	float4 Blasen(float2 p)
	{
		float2 z = floor(p); float4 b = float4(0.0, 0.0, 0.0, 0.0);
		for (int k = 0; k < 9; k++)
		{
			float2 c = z + float2(float(k % 3) - 1.0, float(k / 3) - 1.0);
			float h1 = H(c + 3.0), h2 = H(c + 41.0), gr = 0.22 + 0.36 * h1 * h1;
			float2 d = (p - c - 0.2 - 0.6 * float2(h2, H(c + 77.0))) / gr;
			float l = dot(d, d);
			if (l < 1.0) b = float4(d, smoothstep(0.45, 0.95, l), 1.0);
		}
		return b;
	}
} w;
float Rand = Farbe.r, Luft = Farbe.g, Dicke = 0.3 * Farbe.b;
float3 V = normalize(Blick), n = normalize(N);
// Tropfen (Uv.y über 2): kleine Kugeln, die FALL_WPO bewegt
float tropfen = step(2.0, Uv.y);
// V wächst in der glTF-Datei nach oben, darum + Zeit: so läuft das Wasser hinunter (gut ein Drittel der echten Geschwindigkeit, sonst flimmert es)
// Quer zählt die Richtung, die auf der Fläche liegt: nach vorn P.y, zur Seite P.x. Mit nur einer davon stünde das Muster auf den anderen Flächen still
float2 p = float2(0.0, Uv.y + 40.0 + Zeit * 4.4), g = float2(0.0, 0.0);
float e = 0.018, m = 0.0, vorn = N.x * N.x / max(dot(N.xy, N.xy), 1e-4), teil = smoothstep(0.35, 0.65, vorn);
for (int qi = 0; qi < 2; qi++)
{
	float wi = qi == 0 ? teil : 1.0 - teil;
	if (wi < 0.02) continue;
	float2 pq = float2(qi == 0 ? P.y + 20.0 : P.x + 51.0, p.y);
	pq.x += 0.03 * (w.R(float2(pq.x * 3.0, pq.y * 1.3)) - 0.5);
	float mq = w.W(pq);
	g += wi * float2(w.W(pq + float2(e, 0.0)) - w.W(pq - float2(e, 0.0)), 0.05 * (w.W(pq + float2(0.0, 0.3)) - mq)) * (1.0 - tropfen);
	m += wi * mq;
	if (wi >= 0.5) p.x = pq.x;
}
float3 quer = normalize(cross(float3(0.0, 0.0, 1.0), n) + float3(1e-4, 0.0, 0.0)), ab = cross(n, quer);
float duenn = smoothstep(0.004, 0.05, Dicke);
// Der dünne Film am Fels folgt dessen Korn: Er spiegelt nur schwach und breit. Spiegelglatt lag er wie Klarsichtfolie auf dem Stein
Rau = lerp(0.34, 0.09, max(smoothstep(0.025, 0.09, Dicke), tropfen));
Glanz = lerp(0.04, 0.255, max(smoothstep(0.025, 0.09, Dicke), tropfen));
n = normalize(n + (quer * g.x + ab * g.y) * lerp(0.35, 1.7, duenn) * lerp(1.0, 0.25, smoothstep(0.15, 0.6, N.z)));
// Wo das Wasser auf flachem Fels liegt, läuft es in feinen, dicht gedrängten Wellen. Glatt spiegelte es dort wie ein Kissen aus Folie (Lauf 5)
float flach = smoothstep(0.12, 0.45, N.z) * (1.0 - tropfen);
if (flach > 0.01)
{
	float2 fp = P.xy + float2(Zeit * 1.1, 0.0) + 0.05 * float2(w.R(P.yx * 6.0), w.R(P.xy * 7.0 + 5.0));
	float2 fa = fp * float2(24.0, 15.0) + 90.0, fb = (P.xy + float2(Zeit * 0.7, 0.0)) * float2(47.0, 36.0) + 150.0;
	float h0 = w.R(fa), h2 = w.R(fb);
	float2 fg = float2(w.R(fa + float2(0.35, 0.0)) - h0, w.R(fa + float2(0.0, 0.35)) - h0) + 0.55 * float2(w.R(fb + float2(0.35, 0.0)) - h2, w.R(fb + float2(0.0, 0.35)) - h2);
	n = normalize(n - float3(fg, 0.0) * 1.5 * flach);
	Rau = max(Rau, 0.20 * flach);
	Glanz *= 1.0 - 0.45 * flach;
}
// Luft im Wasser: feine, mitgezogene Schlieren, dazwischen einzelne kleine Blasen
float luft = (1.0 - tropfen) * smoothstep(0.25, 0.95, Luft + 0.8 * (m - 0.5));
float zieh = w.R(p * float2(34.0, 5.0)) * 0.6 + w.R(p * float2(70.0, 17.0)) * 0.4, korn = w.R(p * float2(55.0, 130.0));
float4 bl = w.Blasen(p * float2(24.0, 44.0));
float weiss = luft * saturate(1.15 * smoothstep(0.36, 0.86, zieh + 0.28 * luft - 0.08) * (0.40 + 0.75 * korn) + 0.25 * bl.z);
n = normalize(n + luft * (0.35 * (quer * bl.x + ab * bl.y) + quer * (0.8 * (zieh - 0.5)) + ab * (0.5 * (korn - 0.5))));
n = normalize(n + V * max(0.0, 0.15 - dot(n, V))); // am Umriss kippt die Normale nie nach hinten, sonst flimmert die Kante
NormalWS = n;
// schnelle Wasserfäden fangen auf ihren Kämmen Himmelslicht: feine helle Längsstreifen
weiss = max(0.65 * weiss, (1.0 - tropfen) * 0.36 * smoothstep(0.57, 0.78, 0.5 * w.R(float2(P.x * 70.0 + 3.0, p.y * 1.7)) + 0.5 * w.R(float2(P.y * 70.0 + 9.0, p.y * 1.7))) *
	smoothstep(0.42, 0.62, 0.5 * w.R(float2(P.x * 21.0, p.y * 0.8 + 11.0)) + 0.5 * w.R(float2(P.y * 21.0, p.y * 0.8 + 5.0))) * smoothstep(0.02, 0.08, Dicke) * (1.0 - smoothstep(0.4, 0.8, N.z)));
float nv = saturate(dot(n, V));
// Lichtbrechung: Wohin ginge der Strahl ohne Wasser, wohin geht er mit? Der Unterschied verschiebt das Bild dahinter.
float3 T = refract(-V, n, 1.0 / 1.33);
float3 n0 = normalize(N);
float d1 = (0.02 + Dicke) / max(0.35, -dot(T, n0)), d0 = (0.02 + Dicke) / max(0.35, dot(V, n0));
Versatz = T * d1 + V * d0;
Versatz.z *= 0.3; // sonst stehen die Schichten des Felsens als Querbänder im Wasser
// Ein freier runder Strang ist eine Linse: Der Strahl knickt auch beim Austritt, und der Fels liegt weiter dahinter. Ohne das wirkt er wie flaches Glas
float frei = smoothstep(0.10, 0.24, Dicke) * (1.0 - tropfen);
Versatz.xy *= 1.0 + 2.2 * frei;
Versatz *= min(1.0, lerp(0.13, 0.42, frei) / max(length(Versatz), 1e-4)) * smoothstep(0.0, 0.8, Rand); // am Rand springt das Bild dahinter nicht
// An den runden Rändern lenkt das Wasser den Blick zur Seite: dort wird es dunkler. Dickes Wasser schluckt etwas Rot.
float fr = 0.02 + 0.98 * pow(1.0 - nv, 5.0);
float kante = pow(1.0 - nv, 2.5);
Durch = lerp(float3(0.96, 0.98, 0.97), float3(0.45, 0.50, 0.48), kante * saturate(Dicke / 0.05 + tropfen)) * lerp(1.0, 0.62, tropfen * smoothstep(0.0, 0.8, N.z)) * exp(-min(Dicke, 0.10) * float3(1.0, 0.7, 0.75)) * (1.0 - fr) * (1.0 - weiss);
// Ein dünner Film auf nassem Stein ist fast unsichtbar. Erst wo sich das Wasser sammelt, sieht man es: So hat die Schicht keinen Umriss wie Folie
Deckung = smoothstep(0.0, 0.8, Rand) * max(smoothstep(0.014, 0.060, Dicke), tropfen);
// Im Spiel brennt ein Weiß von 0,6 im Sonnenlicht völlig aus (PC-Runde 24), darum deutlich dunkler als in der Vorschau nötig
// Ein Tropfen ist eine Kugellinse: Er zeigt die Welt auf dem Kopf, unten den hellen Himmel, oben den dunklen Grund
return float3(0.30, 0.325, 0.33) * weiss + float3(0.115, 0.125, 0.13) * tropfen * smoothstep(0.10, 0.85, -N.z) * smoothstep(0.15, 0.55, nv);
"""
SCHIRM_HLSL = r"""
float3 v = mul(float4(Versatz, 0.0), ResolvedView.TranslatedWorldToView).xyz;
float2 u = GetViewportUV(Parameters) + float2(v.x * ResolvedView.ViewToClip[0][0], -v.y * ResolvedView.ViewToClip[1][1]) * 0.5 / max(Weit, 0.1);
return float3(clamp(u, 0.002, 0.998), 0.0);
"""
FALL_WPO = r"""
// Tropfen springen am Fuß auf und fallen zurück. Eckenfarbe R = Nummer des Tropfens, G = 0; Uv.y über 2. N = Richtung von der Kugelmitte.
// Sonst: Verdickungen laufen an den freien Strahlen hinunter, damit sich auch ihr Umriss bewegt und nicht nur der Glanz darauf
if (Uv.y < 2.0)
{
	float stark = smoothstep(0.35, 0.80, Farbe.b) * smoothstep(0.5, 1.0, Farbe.r) * (1.0 - smoothstep(0.3, 0.7, abs(N.z)));
	float welle = sin(Uv.y * 24.0 + Zeit * 50.0 + 3.0 * sin(Uv.x * 5.0) + 1.5 * sin(Uv.y * 9.0 + Zeit * 13.0)) + 0.5 * sin(Uv.y * 53.0 + Zeit * 83.0 + 9.0 * Uv.x);
	// dazu pendelt der ganze Strahl leicht, oben fest, unten mehr
	float pendel = smoothstep(0.35, 0.80, Farbe.b) * (1.0 - smoothstep(0.3, 0.7, abs(N.z)));
	// Nach unten hin schnüren sich die Strahlen ein: Lange Hälse, dazwischen kurze dicke Perlen
	float perle = pow(0.5 + 0.5 * sin(Uv.y * 31.0 + Zeit * 57.0 + 2.2 * sin(Uv.x * 9.0) + 1.2 * sin(Uv.y * 7.0 + Zeit * 11.0)), 3.0);
	stark *= 0.030;
	float3 weht = float3(0.4 * sin(Zeit * 7.0 + 4.0 * Uv.x), sin(Zeit * 9.0 + 5.0 * Uv.x + 1.3 * sin(Zeit * 2.3)), 0.0) * 0.012 * pendel;
	return float3(N.x, N.y, 0.0) * stark * (0.35 * welle + 1.7 * perle - 0.75) + weht;
}
float nr = floor(Farbe.r * 63.0 + 0.5), h1 = frac(sin(nr * 12.99) * 43758.5), lauf = Zeit * (1.1 + 0.9 * h1) + 7.0 * h1;
float t = frac(lauf) * 1.7, runde = fmod(floor(lauf), 89.0);
float3 r = frac(sin(float3(nr * 7.1 + runde * 3.7, nr * 3.3 + runde * 11.9, nr * 5.9 + runde * 6.1)) * 43758.5);
if (Farbe.g > 0.001)
{
	// Grün = Fallhöhe / 3 cm: Dieser Tropfen löst sich von der Felskante, schwillt dort erst an und fällt dann, unterwegs in die Länge gezogen
	float hoehe = 3.0 * Farbe.g, f = frac(Zeit * (0.45 + 0.35 * h1) + 7.0 * h1), reif = smoothstep(0.0, 0.45, f), s = max(f - 0.5, 0.0) * 4.6;
	float weg = min(s * s * 0.55, hoehe);
	if (weg >= hoehe) return float3(0.0, 0.0, 0.05) - N * 0.03; // unten angekommen: verschwindet in der Kante
	return N * 0.016 * (reif - 1.0) + float3(0.0, 0.0, N.z * 0.010 * min(s, 2.0) - weg);
}
if (t > 1.0) return float3(0.0, 0.0, -0.4);   // Pause: unter Wasser
float hoch = 0.06 + 0.40 * r.x * r.x;
return float3(-0.05 - 0.35 * r.y * t, (r.z - 0.5) * 0.6 * t, hoch * 4.0 * t * (1.0 - t));
"""

FARBE_HLSL = r"""
// Natürliche Farbe: jedes Stück etwas anders, dazu wolkige Flecken (hell/dunkel) und welke, bräunliche Stellen
struct FWolke
{
    float H(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
    float R(float3 p)
    {
        float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
        return lerp(lerp(lerp(H(i), H(i + float3(1,0,0)), f.x), lerp(H(i + float3(0,1,0)), H(i + float3(1,1,0)), f.x), f.y),
                    lerp(lerp(H(i + float3(0,0,1)), H(i + float3(1,0,1)), f.x), lerp(H(i + float3(0,1,1)), H(i + float3(1,1,1)), f.x), f.y), f.z);
    }
} w;
float3 q = P + 200.0;
float gross = w.R(q * 0.45) * 0.65 + w.R(q * 1.3) * 0.35;
float fein = w.R(q * 2.1 + 17.0) * 0.6 + w.R(q * 5.3) * 0.4;
float grau = dot(Foto, float3(0.30, 0.59, 0.11));
float3 c = lerp(grau.xxx, Foto, Satt) * lerp(A, B, saturate(0.5 * Zufall + 1.6 * (gross - 0.5) + 0.25));
c = lerp(c, grau * float3(1.12, 0.88, 0.56), Welk * smoothstep(0.56, 0.78, fein * 0.7 + Zufall * 0.3)) * Ecke;
// Strohhalme und helle Blätter leuchteten in der Sonne fast weiß (PC-Runde 27, noch in Lauf 5): Was heller ist als trockenes Gras, wird gedämpft
float hell = dot(c, float3(0.30, 0.59, 0.11));
return c * (min(hell, 0.16) + 0.28 * max(hell - 0.16, 0.0)) / max(hell, 1e-4);
"""

MATT = ("halm", "gras", "wedel", "kraut")
# Zellen des Adernetzes je UV-Einheit: rund 0,2 mm große Felder (gröber sah es aus wie Echsenhaut), wie im echten Buchenblatt
LAUBNETZ = {"kraut": 420.0}
LAUBNETZ_HLSL = r"""
// Trockenes Laub aus der Nähe: Das Foto trägt nur 130 Punkte je cm und wird dort weich. Darüber liegt das feine Adernetz Falllaub trägt seine Adern in der Textur (streu_backen.py).
// des Blattes: helle Äderchen um kleine gewölbte Felder, jedes etwas anders getönt. Nur nah gerechnet.
struct FNetz
{
	float2 H(float2 p) { float3 q = frac(float3(p.x, p.y, p.x) * float3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return frac((q.xx + q.yz) * q.zy); }
} f;
float nah = saturate(1.5 - Weit / 5.0);
float3 c = Farbe;
Hang = Relief;
BRANCH if (nah > 0.0)
{
	float2 p = UV * Dicht;
	p += 0.35 * sin(p.yx * 0.37) + 0.20 * sin(p.yx * 0.91 + 1.7);
	float2 i = floor(p), r = p - i, ort = float2(0.0, 0.0);
	float d1 = 8.0, d2 = 8.0, ton = 0.5;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
	{
		float2 z = float2(float(x), float(y)), h = f.H(i + z), v = z + 0.12 + 0.76 * h - r;
		float d = dot(v, v);
		if (d < d1) { d2 = d1; d1 = d; ort = v; ton = h.x; } else if (d < d2) d2 = d;
	}
	float feld = smoothstep(0.0, 0.30, sqrt(d2) - sqrt(d1));
	c *= lerp(1.0, lerp(1.12, 0.82 + 0.32 * ton, feld), nah);
	Hang = normalize(float3(Relief.xy - ort * 0.13 * feld * nah, max(Relief.z, 0.2)));
}
return c;
"""
ADERN_HLSL = r"""
// Längsadern und helle Mittelrippe der Grashalme aus der Lage quer zum Halm (Eckenfarbe A, 0,5 = Mitte). Nur nah, sonst flimmert es.
// Dazu Alter: Spitzen trocknen braun ein, Ränder vergilben, vereinzelt Rostpunkte. Laengs = Eckenfarbe G (Quadrat der Lage, 1 = Spitze).
struct FHalm
{
	float H(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
	float R(float3 p)
	{
		float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
		return lerp(lerp(lerp(H(i), H(i + float3(1,0,0)), f.x), lerp(H(i + float3(0,1,0)), H(i + float3(1,1,0)), f.x), f.y),
		            lerp(lerp(H(i + float3(0,0,1)), H(i + float3(1,0,1)), f.x), lerp(H(i + float3(0,1,1)), H(i + float3(1,1,1)), f.x), f.y), f.z);
	}
} g;
float q = 2.0 * Quer - 1.0, nah = saturate(1.6 - Weit / 9.0);
float adern = 0.5 + 0.30 * cos(q * 47.0 + 1.9 * sin(q * 5.3 + 0.8)) + 0.20 * cos(q * 83.0 + 2.3 * sin(q * 3.1));   // ungleich breite Adern
float rippe = exp(-q * q * 160.0);
float k = lerp(0.74, 1.10, adern) * lerp(1.0, 0.86, smoothstep(0.80, 1.0, abs(q)));
float l = sqrt(saturate(Laengs)), alt = g.R((P + 300.0) * 1.1 + 40.0 * Zufall), rost = g.R(float3(q * 7.0, l * 46.0, floor(Zufall * 97.0)));
float grau = dot(Farbe, float3(0.30, 0.59, 0.11));
float braun = smoothstep(lerp(0.99, 0.60, alt * alt), 1.04, l + 0.05 * abs(q) + 0.03 * adern);
float gelb = 0.55 * smoothstep(0.35, 1.0, abs(q) + 0.35 * l) * smoothstep(0.48, 0.80, alt);
Farbe = lerp(Farbe, grau * float3(1.36, 1.06, 0.38), gelb);
Farbe = lerp(Farbe, grau * float3(1.18, 0.80, 0.44), 0.90 * braun);
Farbe *= lerp(float3(1.0, 1.0, 1.0), float3(0.62, 0.42, 0.30), nah * smoothstep(0.80, 0.88, rost) * smoothstep(0.40, 0.65, alt));
return Farbe * lerp(1.0, k, nah) * lerp(float3(1.0, 1.0, 1.0), float3(1.45, 1.32, 1.25), rippe * saturate(1.8 - Weit / 14.0));
"""

POLSTER_HLSL = r"""
// Moosblättchen (SM_Polster): UV = quer/längs; Eckenfarbe: Licht im Polster, Zufall je Blättchen, Anteil braun.
// Kein Foto und keine Maske: jedes Blättchen ist echte Form, darum auch ganz nah scharf. Tools/Deko/bild.py liest die Farben mit.
const float3 Satt = float3(0.020, 0.038, 0.009);
const float3 Hell = float3(0.072, 0.098, 0.020);
const float3 Spitze = float3(0.130, 0.148, 0.038);
const float3 Braun = float3(0.050, 0.030, 0.013);
struct FMoosRauschen
{
	float H(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
	float R(float3 p)
	{
		float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
		return lerp(lerp(lerp(H(i), H(i + float3(1,0,0)), f.x), lerp(H(i + float3(0,1,0)), H(i + float3(1,1,0)), f.x), f.y),
		            lerp(lerp(H(i + float3(0,0,1)), H(i + float3(1,0,1)), f.x), lerp(H(i + float3(0,1,1)), H(i + float3(1,1,1)), f.x), f.y), f.z);
	}
} w;
//PIXEL
float gross = w.R((P + 200.0) * 0.55) * 0.7 + w.R((P + 200.0) * 1.7) * 0.3;
float3 c = lerp(Satt, Hell, saturate(0.25 * Zufall + 0.65 * Ecke.g + 1.6 * (gross - 0.50)));
c = lerp(c, Spitze, 0.70 * UV.y * UV.y * smoothstep(0.35, 0.85, Ecke.r));   // frische Spitzen nur oben im Licht
c = lerp(c, Braun, saturate(Ecke.b));
float quer = abs(UV.x - 0.5);
float nah = saturate(1.35 - 280.0 * kPixel);       // Rippe und Zellreihen erst zeigen, wo sie größer als ein Bildpunkt sind
c *= 1.0 + 0.25 * nah * saturate(1.0 - 9.0 * quer);
c *= 1.0 + 0.16 * nah * (w.R(float3(UV.x * 16.0, UV.y * 34.0, Ecke.g * 90.0)) - 0.5) * 2.0;
// Aus der Ferne mittelt sich die Tiefe zwischen den Blättchen zu einem fast schwarzen Fleck: dort heller, nah bleibt es wie es ist
float fern = smoothstep(0.006, 0.024, kPixel);
float licht = lerp(lerp(0.10, 0.45, fern), 1.0, Ecke.r) * (1.0 + 0.30 * fern);
AO = lerp(lerp(0.2, 0.6, fern), 1.0, Ecke.r);
Rough = lerp(0.50, 0.68, w.R(float3(UV * 5.0, Ecke.g * 50.0))) + 0.15 * Ecke.b;
Durch = c * lerp(float3(0.85, 0.95, 0.30), float3(1.25, 1.30, 0.45), UV.y) * licht * (1.0 - 0.7 * Ecke.b);
return c * licht;
"""

KORN_HLSL = r"""
// Sandkörner, Würzelchen, Fichtennadeln: Sorte aus U (Quarz, Ocker, dunkel, Erde, Faser, Nadel), Helligkeit je Korn aus V, dazu je Fleck etwas
const float3 A[6] = { float3(0.115, 0.092, 0.066), float3(0.090, 0.061, 0.032), float3(0.066, 0.058, 0.046), float3(0.047, 0.032, 0.017), float3(0.105, 0.066, 0.037), float3(0.060, 0.029, 0.011) };
const float3 B[6] = { float3(0.195, 0.165, 0.125), float3(0.132, 0.094, 0.050), float3(0.112, 0.101, 0.080), float3(0.080, 0.055, 0.030), float3(0.18, 0.120, 0.067), float3(0.170, 0.084, 0.028) };
const float R[6] = { 0.46, 0.70, 0.58, 0.92, 0.8, 0.55 }, Relief[6] = { 0.55, 0.75, 0.6, 0.9, 0.25, 0.22 };
struct FKornRauschen
{
	float H(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
	// Rauschen (x) und seine Steigung (yzw)
	float4 R(float3 p)
	{
		float3 i = floor(p), f = p - i, u = f * f * (3.0 - 2.0 * f), d = 6.0 * f * (1.0 - f);
		float a = H(i), b = H(i + float3(1,0,0)), c = H(i + float3(0,1,0)), e = H(i + float3(1,1,0));
		float g = H(i + float3(0,0,1)), h = H(i + float3(1,0,1)), k = H(i + float3(0,1,1)), l = H(i + float3(1,1,1));
		float x0 = lerp(lerp(a, b, u.x), lerp(c, e, u.x), u.y), x1 = lerp(lerp(g, h, u.x), lerp(k, l, u.x), u.y);
		return float4(lerp(x0, x1, u.z), d.x * lerp(lerp(b - a, e - c, u.y), lerp(h - g, l - k, u.y), u.z),
			d.y * lerp(lerp(c - a, e - b, u.x), lerp(k - g, l - h, u.x), u.z), d.z * (x1 - x0));
	}
} k;
int s = clamp((int)(UV.x * 5.0 + 0.5), 0, 5);
float3 n = normalize(N), q = P + 100.0;
// Flecken, Grübchen und feine Rauheit; aus der Ferne ausgeblendet, dort flimmerten sie nur
//PIXEL
float nah = saturate(1.3 - 150.0 * kPixel);
float4 grob = k.R(q * 75.0), mittel = k.R(q * 210.0 + 7.0), fein = k.R(q * 520.0 + 3.0);
float3 g = (grob.yzw * 0.5 + mittel.yzw * 0.5 + fein.yzw * 0.35) * Relief[s] * nah;
NormalWS = normalize(n - 0.8 * (g - n * dot(g, n)));
float hell = frac(UV.y + Zufall * 0.61);
float3 c = lerp(A[s], B[s], saturate(hell + 0.9 * (grob.x - 0.5) * nah)) * (0.65 + 0.5 * hell);
c *= lerp(1.0, s == 3 ? 0.28 + 0.50 * grob.x + 0.65 * mittel.x + 0.35 * fein.x : 0.60 + 0.55 * mittel.x + 0.25 * fein.x, nah);
c = lerp(c, float3(0.085, 0.054, 0.033), 0.6 * nah * smoothstep(0.58, 0.80, 0.6 * grob.x + 0.4 * mittel.x)); // anhaftende Erde
Rough = saturate(R[s] + 0.25 * nah * (mittel.x - 0.4));
AO = saturate(Licht.r);                 // Teppich aus Krümeln: gebackenes Licht zwischen den Bröckchen, sonst 1
return c * lerp(0.22, 1.0, AO);
"""

FLECHTE_HLSL = r"""
// Flechten auf Felsen (Tools/Deko/flechten_backen.py): UV.x = Art + 0,1 + 0,8 * Ton. Je Art drei Farben: Lager und Fruchtkörper, Scholle, heller Rand
const float3 Tief[4] = { float3(0.030, 0.026, 0.021), float3(0.013, 0.013, 0.010), float3(0.040, 0.034, 0.024), float3(0.150, 0.042, 0.008) };
const float3 Mitte[4] = { float3(0.180, 0.184, 0.158), float3(0.145, 0.155, 0.062), float3(0.128, 0.148, 0.108), float3(0.200, 0.095, 0.020) };
const float3 Licht[4] = { float3(0.290, 0.292, 0.258), float3(0.215, 0.225, 0.095), float3(0.215, 0.238, 0.180), float3(0.290, 0.155, 0.036) };
struct FKornRauschen
{
	float H(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }
	// Rauschen (x) und seine Steigung (yzw)
	float4 R(float3 p)
	{
		float3 i = floor(p), f = p - i, u = f * f * (3.0 - 2.0 * f), d = 6.0 * f * (1.0 - f);
		float a = H(i), b = H(i + float3(1,0,0)), c = H(i + float3(0,1,0)), e = H(i + float3(1,1,0));
		float g = H(i + float3(0,0,1)), h = H(i + float3(1,0,1)), k = H(i + float3(0,1,1)), l = H(i + float3(1,1,1));
		float x0 = lerp(lerp(a, b, u.x), lerp(c, e, u.x), u.y), x1 = lerp(lerp(g, h, u.x), lerp(k, l, u.x), u.y);
		return float4(lerp(x0, x1, u.z), d.x * lerp(lerp(b - a, e - c, u.y), lerp(h - g, l - k, u.y), u.z),
			d.y * lerp(lerp(c - a, e - b, u.x), lerp(k - g, l - h, u.x), u.z), d.z * (x1 - x0));
	}
} k;
int s = clamp((int)UV.x, 0, 3);
float ton = saturate((UV.x - (float)s - 0.1) / 0.8);
float3 n = normalize(N), q = P + 100.0;
//PIXEL
float nah = saturate(1.3 - 150.0 * kPixel);
float4 grob = k.R(q * 60.0), fein = k.R(q * 260.0 + 7.0);
float3 g = (grob.yzw * 0.30 + fein.yzw * 0.45) * nah;
NormalWS = normalize(n - 0.7 * (g - n * dot(g, n)));
float t = saturate(ton + nah * (0.22 * (grob.x - 0.5) + 0.20 * (fein.x - 0.5)));
float3 c = t < 0.55 ? lerp(Tief[s], Mitte[s], smoothstep(0.05, 0.55, t)) : lerp(Mitte[s], Licht[s], (t - 0.55) / 0.45);
c *= 0.86 + 0.28 * k.R(q * 2.3).x;
Rough = 0.90;
AO = saturate(Ecke.r);
return c * lerp(0.55, 1.0, AO);
"""

GLAS_HLSL = r"""
// Blätter, die über die Scheibe hinausragen, schmiegen sich von innen ans Glas (GlasMin/GlasMax in cm, rund: Radius > 0).
// Der letzte Millimeter wird gestaucht statt abgeschnitten: lägen alle in einer Ebene, flimmerten sie ineinander.
struct FGlas { float R(float e) { const float m = 0.10; return e < m ? m * exp((max(e, -0.8) - m) / m) : e; } } g;
float2 q = P.xy;
float2 mid = 0.5 * (GlasMin.xy + GlasMax.xy);
if (GlasR > 0.0)
{
	float2 d = q - mid;
	float l = max(length(d), 0.001), innen = GlasR - 0.02;
	q = mid + d * ((innen - g.R(innen - l)) / l);
}
else
{
	float2 lo = GlasMin.xy + 0.02, hi = GlasMax.xy - 0.02;
	q = lo + float2(g.R(q.x - lo.x), g.R(q.y - lo.y));
	q = hi - float2(g.R(hi.x - q.x), g.R(hi.y - q.y));
}
return float3(q - P.xy, 0.0);
"""

WIND_HLSL = r"""
// Luftzug wie von einem langsam schwenkenden Ventilator, danach bleibt alles im Glas (GLAS_HLSL). Ecke: G Flattern, B Biegung
// (1 = 8 cm hoher biegsamer Halm). Biege = seitlicher Weg je cm Höhe bei voller Böe, Flatter in cm.
float2 Hin = float2(0.35, -0.94);
float w = dot(P.xy, Hin), k = dot(P.xy, float2(Hin.y, -Hin.x));
float schwenk = 0.62 + 0.38 * sin(Zeit * 0.41);
float boe = 0.50 + 0.28 * sin(Zeit * 1.27 - w * 0.33 + 0.8 * sin(Zeit * 0.31)) + 0.22 * sin(Zeit * 2.13 - w * 0.61 + k * 0.37);
boe = saturate(boe) * schwenk;
float ph = w * 1.9 + k * 2.7 + P.z * 0.8;
float zitter = 0.6 * sin(Zeit * 6.3 - ph) + 0.4 * sin(Zeit * 9.7 - ph * 1.7);
float quer = sin(Zeit * 5.1 - ph * 1.3);
float weg = 8.0 * Ecke.b * Biege * (0.12 + boe * boe + 0.10 * boe * zitter);
float3 off = float3(Hin * weg, -weg * weg * 0.12);
off += float3(Hin * zitter * 0.7 + float2(Hin.y, -Hin.x) * quer * 0.5, zitter * 0.6) * (Flatter * Ecke.g * (0.25 + boe));
off *= Wind;
float3 Q = P + off;
//GLAS
return float3(q - Q.xy, 0.0) + off;
"""

SCAN_HLSL = r"""
// Echter Scan (Fels, Stamm): Foto und Relief bleiben, wie sie sind. Dazu nur Licht in Spalten (Ecke.r), Erde am Fuß (Ecke.g = 0),
// feuchter Fuß, Moosanflug in den Mulden der Oberseiten und ganz nah etwas Korn, wo das Foto weich wird.
struct FScan
{
	float H(float3 p) { p = frac(p * 0.3183099 + float3(0.71, 0.113, 0.419)); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
	float N(float3 x)
	{
		float3 i = floor(x), f = frac(x);
		f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(lerp(H(i), H(i + float3(1, 0, 0)), f.x), lerp(H(i + float3(0, 1, 0)), H(i + float3(1, 1, 0)), f.x), f.y),
			lerp(lerp(H(i + float3(0, 0, 1)), H(i + float3(1, 0, 1)), f.x), lerp(H(i + float3(0, 1, 1)), H(i + float3(1, 1, 1)), f.x), f.y), f.z);
	}
} f;
//PIXEL
float px = kPixel, nah = saturate(1.4 - px * 160.0);
float3 n = normalize(Nah);
float grau = dot(Foto, float3(0.30, 0.59, 0.11));
float3 c = lerp(grau.xxx, Foto, Satt) * Ton;
float fein = f.N(P * 24.0) * 0.6 + f.N(P * 61.0) * 0.4;
BRANCH if (nah > 0.0) c *= 1.0 + 0.30 * nah * (f.N(P * 150.0) + 0.6 * f.N(P * 330.0) - 0.8);
c *= 0.82 + 0.36 * f.N(P * 0.7 + 5.0);
// Mineralkorn: helle und dunkle Körner von 0,1 bis 0,3 mm, sonst wirkt der Stein wie geknetet
float mn = Korn * saturate(1.4 - px * 130.0);
BRANCH if (mn > 0.0) c *= 1.0 + mn * (0.55 * smoothstep(0.62, 0.80, f.N(P * 95.0 + 9.0)) - 0.50 * smoothstep(0.62, 0.80, f.N(P * 80.0 + 71.0)));
// Krustenflechten: Rosetten von 2 bis 9 mm mit scharfem, gelapptem Rand (wie FELS_HLSL)
float flechte = 0.0, saum = 0.0, lt = 0.0, wo = Korn * Ecke.g * saturate(Ecke.r * 1.6);
BRANCH if (wo > 0.0)
{
	float3 lq = P / 1.25 + 0.10 * (f.N(P * 7.0) - 0.5) + 0.05 * (f.N(P * 19.0) - 0.5) + 31.0, li = floor(lq), lr = lq - li;
	float3 lu = -step(lr, float3(1.0, 1.0, 1.0) * (0.235 + px)), lo = step(float3(1.0, 1.0, 1.0) * (0.765 - px), lr);
	for (float lz = lu.z; lz <= lo.z; lz++) for (float ly = lu.y; ly <= lo.y; ly++) for (float lx = lu.x; lx <= lo.x; lx++)
	{
		float3 lc = li + float3(lx, ly, lz);
		float h1 = f.H(lc);
		BRANCH if (h1 >= 0.86)
		{
			float h2 = f.H(lc + 17.0), h3 = f.H(lc + 43.0);
			float gr = 0.12 + 0.30 * h2 * h2, ld = length(lq - lc - 0.2 - 0.6 * float3(h2, h3, frac(h1 * 31.0))) / gr, lw = 0.03 + px / gr;
			float da = smoothstep(1.0 + lw, 1.0 - lw, ld);
			if (da > flechte) { flechte = da; saum = smoothstep(0.62, 0.95, ld); lt = h3; }
		}
	}
}
BRANCH if (flechte > 0.0)
{
	float3 lf = lt < 0.65 ? float3(0.235, 0.240, 0.205) : (lt < 0.85 ? float3(0.190, 0.185, 0.110) : float3(0.330, 0.200, 0.060));
	c = lerp(c, lf * (0.45 + 0.4 * saum + 0.5 * fein), 0.85 * wo * flechte * smoothstep(0.30, 0.50, f.N(P * 13.0) + 0.25 * saum));
}
float gruen = Moos * smoothstep(0.15, 0.65, normalize(N).z) * Ecke.g;
BRANCH if (gruen > 0.0) gruen *= smoothstep(0.44, 0.60, 0.72 * (f.N(P * 1.3 + 11.0) * 0.6 + f.N(P * 3.4) * 0.4) + 0.28 * fein + 0.16 * (0.5 - grau));
c = lerp(c, lerp(float3(0.022, 0.034, 0.009), float3(0.085, 0.105, 0.026), fein) * (0.7 + grau), 0.85 * gruen);
float erde = 1.0 - Ecke.g;
BRANCH if (erde > 0.0)     // Erde am Fuß: Spritzer und Krümel in den Mulden, kein glatter Anstrich
{
	erde = smoothstep(0.60, 0.80, 0.72 * erde + 0.90 * (0.5 * (fein + f.N(P * 9.0)) - 0.5) + 0.35 * (1.0 - Ecke.r));
	c = lerp(c * lerp(1.0, 0.75, 1.0 - Ecke.g), float3(0.052, 0.034, 0.021) * (0.35 + 1.3 * fein), 0.88 * erde);
}
float tief = pow(0.15 + 0.85 * Ecke.r, 1.6);
c *= lerp(float3(0.30, 0.27, 0.24), 1.10, tief);
NormalWS = n;
Rough = saturate(lerp(Maske.g, 0.92, gruen) - 0.05 * (1.0 - Ecke.g));
// Block im Spritzwasser am Bach (Zufall + 1): dunkel, das Korn glitzert
float nass = Zufall >= 1.0 ? smoothstep(0.10, 0.45, 0.45 + 0.6 * (fein - 0.5)) * (1.0 - 0.5 * gruen) : 0.0;
c *= lerp(float3(1.0, 1.0, 1.0), float3(0.34, 0.35, 0.33), nass);
Rough = lerp(Rough, 0.30 + 0.20 * fein, nass);
AO = lerp(0.35, 1.0, Ecke.r) * lerp(1.0, Maske.r, 0.6);
return c;
"""

FELS_HLSL = r"""
// Fels mit eigenem Foto: Schatten in Rissen (Ecke.r), Erde am Fuß (Ecke.g = 0), dazu Flechten und Moosanflug.
// Ganz nah sind Foto und Relief des Scans verzogen (Haare statt Stein). Dort bleibt vom Foto nur die grobe Tönung, und das
// Korn kommt aus einem echten Felsfoto in Weltmaßen (T_Stein_fels, dreiseitig, zwei Größen). Nah = Normale des eigenen Fotos.
// Tempo: Füllt der Fels das Bild, rechnet jeder Bildpunkt alles. Darum steht jedes Rauschen hinter der Frage, ob es hier
// überhaupt etwas ändert (BRANCH). Das Bild bleibt gleich, Vergleich: Tools/Deko/fels_bild.js mit AE_DEKO.
struct FFels
{
	float H(float3 p) { p = frac(p * 0.3183099 + float3(0.71, 0.113, 0.419)); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
	float N(float3 x)
	{
		float3 i = floor(x), f = frac(x);
		f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(lerp(H(i), H(i + float3(1, 0, 0)), f.x), lerp(H(i + float3(0, 1, 0)), H(i + float3(1, 1, 0)), f.x), f.y),
			lerp(lerp(H(i + float3(0, 0, 1)), H(i + float3(1, 0, 1)), f.x), lerp(H(i + float3(0, 1, 1)), H(i + float3(1, 1, 1)), f.x), f.y), f.z);
	}
	float W(float3 p, float px)   // vier Lagen, jede blendet aus, bevor sie feiner als ein Bildpunkt wird
	{
		float s = 0.0, a = 0.5, f = 1.0;
		for (int i = 0; i < 4; i++) { float da = saturate(1.0 - px * f * 1.5), r = 0.5; BRANCH if (da > 0.0) r = lerp(0.5, N(p * f), da); s += a * r; a *= 0.5; f *= 2.13; }
		return s / 0.9375;
	}
	float4 G(float3 x)     // Rauschen mit Steigung (xyz) und Wert (w)
	{
		float3 i = floor(x), t = frac(x), u = t * t * (3.0 - 2.0 * t), d = 6.0 * t * (1.0 - t);
		float a = H(i), b = H(i + float3(1, 0, 0)), c = H(i + float3(0, 1, 0)), e = H(i + float3(1, 1, 0));
		float g = H(i + float3(0, 0, 1)), h = H(i + float3(1, 0, 1)), j = H(i + float3(0, 1, 1)), k = H(i + float3(1, 1, 1));
		float4 z = float4(lerp(a, b, u.x), lerp(c, e, u.x), lerp(g, h, u.x), lerp(j, k, u.x));
		float2 y = float2(lerp(z.x, z.y, u.y), lerp(z.z, z.w, u.y));
		float dx = lerp(lerp(b - a, e - c, u.y), lerp(h - g, k - j, u.y), u.z), dy = lerp(z.y - z.x, z.w - z.z, u.z);
		return float4(d.x * dx, d.y * dy, d.z * (y.y - y.x), lerp(y.x, y.y, u.z));
	}
} f;
//PIXEL
float px = kPixel;
float nahe = 1.0 - smoothstep(0.006, 0.026, px);
float3 n = normalize(lerp(Nah, normalize(N), 0.9 * nahe));
float3 foto = Texture2DSampleLevel(Foto, FotoSampler, UV, 4.0).rgb;
foto = lerp(Scharf, foto, 0.85 * nahe);
foto = lerp(dot(foto, float3(0.30, 0.59, 0.11)).xxx, foto, 0.45);      // grauer Kalk, darauf ockerfarbene Verwitterung
foto.g = min(foto.g, 0.50 * (foto.r + foto.b) + 0.004);      // der Scan trägt grellgrüne Moosflecken
float ocker = f.W(P * 0.9 + 23.0, px * 0.9), steil = saturate(1.0 - abs(N.z) * 1.3);
foto *= lerp(float3(0.96, 1.0, 1.05), float3(1.14, 0.98, 0.76), smoothstep(0.42, 0.66, ocker));
BRANCH if (steil > 0.0) foto *= lerp(1.0, 0.62, smoothstep(0.52, 0.68, f.W(float3(P.xy * 3.1, P.z * 0.32) + 47.0, px * 3.1)) * steil);   // dunkle Ablaufspuren an steilen Seiten
float3 w = pow(abs(normalize(N)), 5.0); w /= max(w.x + w.y + w.z, 1e-5);
float3 q = P / 2.6 + float3(0.17, 0.53, 0.29), z = P / 0.8 + float3(0.31, 0.77, 0.13);
float lodQ = max(log2(px * 2048.0 / 2.6) - 0.5, 0.0), lodZ = max(log2(px * 2048.0 / 0.8) - 0.5, 0.0);
#define FTQ(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, lodQ)
#define FTZ(T, uv) Texture2DSampleLevel(T, T##Sampler, uv, lodZ)
// Von den drei Seiten zählt fast immer nur eine oder zwei: unter 1 % Gewicht gar nicht erst lesen
w = max(w - 0.01, 0.0); w /= w.x + w.y + w.z;
float gross = 0.0, klein = 0.0;
float3 g = float3(0.0, 0.0, 0.0);
BRANCH if (w.x > 0.0)
{
	gross += w.x * dot(FTQ(Stein, q.yz).rgb, float3(1.0, 1.0, 1.0)); klein += w.x * dot(FTZ(Stein, z.yz).rgb, float3(1.0, 1.0, 1.0));
	float2 bX = (FTQ(Relief, q.yz).xy * 2.0 - 1.0) + 0.9 * (FTZ(Relief, z.yz).xy * 2.0 - 1.0);
	g += float3(0.0, bX.x, -bX.y) * w.x;
}
BRANCH if (w.y > 0.0)
{
	gross += w.y * dot(FTQ(Stein, q.xz).rgb, float3(1.0, 1.0, 1.0)); klein += w.y * dot(FTZ(Stein, z.xz).rgb, float3(1.0, 1.0, 1.0));
	float2 bY = (FTQ(Relief, q.xz).xy * 2.0 - 1.0) + 0.9 * (FTZ(Relief, z.xz).xy * 2.0 - 1.0);
	g += float3(bY.x, 0.0, -bY.y) * w.y;
}
BRANCH if (w.z > 0.0)
{
	gross += w.z * dot(FTQ(Stein, q.xy).rgb, float3(1.0, 1.0, 1.0)); klein += w.z * dot(FTZ(Stein, z.xy).rgb, float3(1.0, 1.0, 1.0));
	float2 bZ = (FTQ(Relief, q.xy).xy * 2.0 - 1.0) + 0.9 * (FTZ(Relief, z.xy).xy * 2.0 - 1.0);
	g += float3(bZ.x, -bZ.y, 0.0) * w.z;
}
gross /= 1.05; klein /= 1.05;
#undef FTQ
#undef FTZ
// Das Foto zieht sich an den steilen Seiten der kleinen Höcker zu Haaren. Die feine Struktur ist darum hauptsächlich
// räumlich gerechnet (wie das Korn im Stein selbst), Foto und Relief liegen nur schwach darüber.
float4 rauh = float4(0, 0, 0, 0); float ra = 0.5, rf = 7.0;
for (int ri = 0; ri < 5; ri++)
{
	float da = saturate(1.6 - px * rf * 2.2);
	BRANCH if (da > 0.0) { float4 t = f.G(P * rf + 13.0 * float(ri)); t.w -= 0.5; rauh += t * ra * da; }
	ra *= 0.66; rf *= 2.17;
}
g = 0.40 * g - 1.5 * rauh.xyz;
NormalWS = normalize(n + (g - n * dot(g, n)));
float fein = f.W(P * 26.0, px * 26.0);
float korn = saturate(0.5 * klein);
float3 c = foto * Ton * lerp(1.0, gross, 0.55) * lerp(1.0, klein, 0.30) * (1.0 + 0.85 * clamp(rauh.w, -0.6, 0.7));
// Einzelne Mineralkörner von 0,1 bis 0,3 mm: hell oder schwarz
float mk = 0.0, mz = 0.0, mn = saturate(1.4 - px * 130.0);
BRANCH if (mn > 0.0)
{
	mk = f.N(P * 95.0 + 9.0); mz = f.N(P * 80.0 + 71.0);
	BRANCH if (mk > 0.61) mk += 0.25 * f.N(P * 31.0);              // darunter reicht es auch mit der zweiten Lage nicht
	BRANCH if (mz > 0.63) mz += 0.25 * f.N(P * 27.0 + 5.0);
	mk = smoothstep(0.86, 1.02, mk); mz = smoothstep(0.88, 1.04, mz);
	c *= 1.0 + mn * (0.40 * mk - 0.38 * mz);
}
// Krustenflechten: Rosetten von 2 bis 9 mm mit scharfem, gelapptem Rand, grau, gelbgrün oder ocker
// Je Zelle höchstens eine: Mitte 0,2 bis 0,8 der Zelle, Reichweite 0,4326 + px. Nachbarzellen reichen also nur nah an ihrer
// Grenze herein, das spart meist 24 von 27 Zellen.
float flechte = 0.0, saum = 0.0, lt = 0.0, wo = Ecke.g * saturate(Ecke.r * 1.6);
BRANCH if (wo > 0.0)
{
	float3 lq = P / 1.25 + 0.10 * (f.N(P * 7.0) - 0.5) + 0.05 * (f.N(P * 19.0) - 0.5) + 31.0, li = floor(lq), lr = lq - li;
	float3 lu = -step(lr, float3(1.0, 1.0, 1.0) * (0.235 + px)), lo = step(float3(1.0, 1.0, 1.0) * (0.765 - px), lr);
	for (float lz = lu.z; lz <= lo.z; lz++) for (float ly = lu.y; ly <= lo.y; ly++) for (float lx = lu.x; lx <= lo.x; lx++)
	{
		float3 lc = li + float3(lx, ly, lz);
		float h1 = f.H(lc);
		BRANCH if (h1 >= 0.90)
		{
			float h2 = f.H(lc + 17.0), h3 = f.H(lc + 43.0);
			float gr = 0.12 + 0.30 * h2 * h2, ld = length(lq - lc - 0.2 - 0.6 * float3(h2, h3, frac(h1 * 31.0))) / gr, lw = 0.03 + px / gr;
			float da = smoothstep(1.0 + lw, 1.0 - lw, ld);
			if (da > flechte) { flechte = da; saum = smoothstep(0.62, 0.95, ld); lt = h3; }
		}
	}
}
BRANCH if (flechte > 0.0)
{
	float3 lf = lt < 0.65 ? float3(0.235, 0.240, 0.205) : (lt < 0.85 ? float3(0.190, 0.185, 0.110) : float3(0.330, 0.200, 0.060));
	flechte *= smoothstep(0.35, 0.50, f.W(P * 13.0, px * 13.0) + 0.25 * saum) * wo;
	c = lerp(c, lf * (0.55 + 0.5 * saum + 0.5 * korn) * lerp(1.0, gross, 0.4), 0.88 * flechte);
}
float moos = saturate(N.z * 1.4 - 0.2);
BRANCH if (moos > 0.0)
{
	moos *= smoothstep(0.50, 0.64, f.W(P * 1.1 + 11.0, px * 1.1) * 0.8 + fein * 0.2);
	c = lerp(c, float3(0.040, 0.043, 0.016) * (0.5 + fein), moos * 0.65);
}
float erde = 1.0 - Ecke.g;
BRANCH if (erde > 0.0)     // Erde am Fuß: Spritzer und Krümel in den Mulden, kein glatter Anstrich
{
	erde = smoothstep(0.42, 0.70, 0.72 * erde + 0.55 * (0.5 * (fein + f.W(P * 6.0, px * 6.0)) - 0.5) + 0.35 * (1.0 - Ecke.r));
	c = lerp(c * lerp(1.0, 0.75, 1.0 - Ecke.g), float3(0.052, 0.034, 0.021) * (0.35 + 1.3 * fein), 0.88 * erde);
}
// Wand am Bach: Ecke.b = 0 ist nass, dunkel und glänzend, in den Fugen steht ein grüner Algenfilm. Alle anderen Felsen haben dort 1.
float nass = smoothstep(0.15, 0.85, 1.0 - Ecke.b + 0.35 * (fein - 0.5) * step(Ecke.b, 0.99));
BRANCH if (nass > 0.0) c = lerp(c, c * float3(0.27, 0.28, 0.265) + float3(0.0, 0.0035, 0.0) * f.W(P * 2.3 + 5.0, px * 2.3), nass);
float tief = pow(0.2 + 0.8 * Ecke.r, 1.5);
c *= lerp(float3(0.34, 0.29, 0.25), 1.08, tief);
Rough = saturate(0.60 + 0.30 * fein + 0.12 * moos + 0.12 * flechte - 0.10 * mn * mk);
// Nasser Stein: Das Korn bleibt rau und fühlbar, nur seine Kuppen glitzern. Halbglatte Flächen sahen im Spiel wie Folie oder Leder aus (Runde 25, 26)
float kuppe = smoothstep(0.05, 0.32, rauh.w + 0.5 * mn * mk);
Rough = lerp(Rough, lerp(0.80, 0.30, kuppe), nass);
c *= 1.0 + nass * (0.55 * clamp(rauh.w, -0.6, 0.8) - 0.30 * mn * mk);
NormalWS = normalize(NormalWS - 0.25 * nass * rauh.xyz);
AO = lerp(0.4, 1.0, Ecke.r);
return c;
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


def deko_material(h, key, tex, name=None):
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    leaf = key in LEAF
    m = h["new_material"](name or "M_Deko_" + key)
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
        dunkel, hell, satt, welk = TINT[key]
        ecke = (h["const1"](m, 1.0, -900, -400), "")
        if key == "moos":  # Eckenfarbe: Büschel unten dunkel
            ecke = (h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -400), "R")
        base = (_custom(h, m, FARBE_HLSL, "Natürliche Farbe", [
            ("Foto", col, "RGB"),
            ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -500), ""),
            ("Zufall", _random(h, m), ""),
            ("Ecke", ecke[0], ecke[1]),
            ("A", h["const3"](m, dunkel, -1100, 150), ""),
            ("B", h["const3"](m, hell, -1100, 220), ""),
            ("Satt", h["const1"](m, satt, -1100, 290), ""),
            ("Welk", h["const1"](m, welk, -1100, 360), ""),
        ], [], -600, -300), "")
    relief = (nor, "RGB")
    if key in LAUBNETZ:
        base, relief = _laubnetz(h, m, key, base, nor)
    MEL.connect_material_property(base[0], base[1], P.MP_BASE_COLOR)
    MEL.connect_material_property(relief[0], relief[1], P.MP_NORMAL)
    MEL.connect_material_property(mask, "R", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(mask, "G", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.35, -400, 400), "", P.MP_SPECULAR)
    if leaf:
        MEL.connect_material_property(mask, "B", P.MP_OPACITY_MASK)
        # Gegenlicht scheint gelbgrün durchs Blatt
        thru = _mul(h, m, base, (h["const3"](m, (0.45, 0.55, 0.2), -600, 700), ""), -400, 650)
        MEL.connect_material_property(thru[0], thru[1], P.MP_SUBSURFACE_COLOR)
        _pressed_to_glass(h, m)
    return h["finish"](m)


def _custom(h, m, code, desc, inputs, outputs, x=-400, y=0):
    """Custom-Knoten: inputs = [(Name, Knoten, Ausgang)], outputs = [(Name, Anzahl Werte)]."""
    T = unreal.CustomMaterialOutputType
    cu = h["expr"](m, unreal.MaterialExpressionCustom, x, y)
    cu.set_editor_property("code", code)
    cu.set_editor_property("description", desc)
    cu.set_editor_property("output_type", T.CMOT_FLOAT3)
    ins = []
    for n, _, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    cu.set_editor_property("inputs", ins)
    outs = []
    for n, k in outputs:
        co = unreal.CustomOutput()
        co.set_editor_property("output_name", n)
        co.set_editor_property("output_type", T.CMOT_FLOAT3 if k == 3 else T.CMOT_FLOAT1)
        outs.append(co)
    cu.set_editor_property("additional_outputs", outs)
    for n, e, out in inputs:
        _connect(h, e, out, cu, n)
    return cu


def _laubnetz(h, m, key, base, nor):
    """Feines Adernetz auf trockenem Laub (LAUBNETZ_HLSL). Gibt Farbe und Relief zurück."""
    cu = _custom(h, m, LAUBNETZ_HLSL, "Adernetz", [
        ("Farbe", base[0], base[1]),
        ("Relief", nor, "RGB"),
        ("UV", h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -1100, 800), ""),
        ("Weit", h["expr"](m, unreal.MaterialExpressionPixelDepth, -1100, 900), ""),
        ("Dicht", h["const1"](m, LAUBNETZ[key], -1100, 1000), ""),
    ], [("Hang", 3)], -350, -500)
    return (cu, ""), (cu, "Hang")


def _tex_object(h, m, tex, sampler, name, y):
    t = h["expr"](m, unreal.MaterialExpressionTextureObjectParameter, -900, y)
    t.set_editor_property("parameter_name", name)
    t.set_editor_property("texture", tex)
    t.set_editor_property("sampler_type", sampler)
    return t


def stein_material(h, key, tex):
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    _, tile, dark, mid, light, rough = BACHFELS if key == "bachfels" else STEIN[key]
    m = h["new_material"]("M_Deko_" + key)
    m.set_editor_property("tangent_space_normal", False)
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    code = STEIN_HLSL.replace("//PIXEL", PIXEL_HLSL).replace("//KOERNCHEN", KOERNCHEN_HLSL)
    if key == "krume":  # unter dem Humus hat ein Krümel die Farbe der Erde dort (deep in SAND_HLSL), sonst wirkt er aufgestreut
        code = code.replace("//UNTEN", "col *= lerp(float3(1.0, 1.0, 1.0), float3(1.15, 1.2, 1.4), smoothstep(1.2, 2.6, %.2f - P.z));" % h["soil"]
                            + """
// Auf der Erdwand bringt jedes Stück die Farbe des Fotos dahinter mit (Erdwand.cpp, Ton), jedes Korn seine eigene Helligkeit
if (Zufall >= 3.5)
{
	float ton = Zufall - 4.0;
	float3 t7 = floor(float3(fmod(ton, 128.0), fmod(ton / 128.0, 128.0), ton / 16384.0) + 0.001) / 127.0;
	col = t7 * t7 * (0.42 + 0.50 * Sauber.b);
}""")
    cu = _custom(h, m, code, "Stein dreiseitig", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -300), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -200), ""),
        ("Zufall", _random(h, m), ""),
        ("Sauber", h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -20), ""),
        ("Kachel", h["const1"](m, tile, -900, 50), ""),
        ("Dunkel", h["const3"](m, dark, -900, 120), ""),
        ("Mittel", h["const3"](m, mid, -900, 190), ""),
        ("Hell", h["const3"](m, light, -900, 260), ""),
        ("RauMin", h["const1"](m, rough, -900, 330), ""),
        ("Tiefe", h["expr"](m, unreal.MaterialExpressionPixelDepth, -900, -400), ""),
        ("Texel", h["const1"](m, 1024.0 if key == "krume" else 2048.0, -900, -480), ""),
        ("Fein", h["const1"](m, 9.0 if key == "krume" else 4.3, -900, 360), ""),  # Krümel sieht man auf Ameisenhöhe
        ("Foto", _tex_object(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, "Foto", 400), ""),
        ("Relief", _tex_object(h, m, tex["normal"], S.SAMPLERTYPE_LINEAR_COLOR, "Relief", 550), ""),
        ("Maske", _tex_object(h, m, tex["maske"], S.SAMPLERTYPE_MASKS, "Maske", 700), ""),
    ], [("NormalWS", 3), ("Rough", 1), ("AO", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(h["const1"](m, 0.35, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


WURZEL_HLSL = r"""
// Feine Wurzel: hellbeige bis braun, längs gerieft, in Flecken klebt Erde daran. UV.x = rundherum, UV.y = Länge
float a = 0.0, b = 0.0;
for (int o = 0; o < 2; o++)
{
	float3 p = P * (o == 0 ? 4.0 : 34.0) + 17.0 * o, i = floor(p), f = p - i;
	f = f * f * (3.0 - 2.0 * f);
	float s = 0.0;
	for (int e = 0; e < 8; e++)
	{
		float3 c = float3(e & 1, (e >> 1) & 1, (e >> 2) & 1), k = frac((i + c) * float3(0.1031, 0.1030, 0.0973));
		k += dot(k, k.yzx + 33.33);
		float3 g = lerp(1.0 - f, f, c);
		s += frac((k.x + k.y) * k.z) * g.x * g.y * g.z;
	}
	if (o == 0) a = s; else b = s;
}
float rille = 0.5 + 0.5 * sin(UV.x * 44.0 + 5.0 * b);
float3 col = lerp(float3(0.085, 0.055, 0.034), float3(0.215, 0.158, 0.100), smoothstep(0.25, 0.75, a));
col *= (0.72 + 0.40 * b) * lerp(0.82, 1.06, rille);
float erde = smoothstep(0.52, 0.66, 0.55 * b + 0.45 * (1.0 - a));
col = lerp(col, float3(0.100, 0.078, 0.058) * (0.7 + 0.6 * b), 0.85 * erde);
Rough = lerp(0.72, 0.95, erde);
return col;
"""


def wurzel_material(h):
    """Wurzeln in der geöffneten Erde (Deko/Bruch.cpp). Mit der Rinde vom Zweig sahen sie aus wie Draht (PC-Runde 23)."""
    P = unreal.MaterialProperty
    m = h["new_material"]("M_Deko_wurzel")
    cu = _custom(h, m, WURZEL_HLSL, "Feine Wurzel", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -400), ""),
        ("UV", h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -900, -200), ""),
    ], [("Rough", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.25, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


def korn_material(h):
    P = unreal.MaterialProperty
    m = h["new_material"]("M_Deko_korn")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    m.set_editor_property("tangent_space_normal", False)
    cu = _custom(h, m, KORN_HLSL.replace("//PIXEL", PIXEL_HLSL), "Sandkörner", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -400), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -300), ""),
        ("UV", h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -900, -200), ""),
        ("Zufall", _random(h, m), ""),
        ("Tiefe", h["expr"](m, unreal.MaterialExpressionPixelDepth, -900, -500), ""),
        ("Licht", h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -600), ""),
    ], [("NormalWS", 3), ("Rough", 1), ("AO", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(h["const1"](m, 0.4, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


def flechte_material(h):
    P = unreal.MaterialProperty
    m = h["new_material"]("M_Deko_flechte")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    m.set_editor_property("tangent_space_normal", False)
    cu = _custom(h, m, FLECHTE_HLSL.replace("//PIXEL", PIXEL_HLSL), "Flechten", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -400), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -300), ""),
        ("UV", h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -900, -200), ""),
        ("Tiefe", h["expr"](m, unreal.MaterialExpressionPixelDepth, -900, -500), ""),
        ("Ecke", h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -600), ""),
    ], [("NormalWS", 3), ("Rough", 1), ("AO", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(h["const1"](m, 0.25, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


def polster_material(h):
    P = unreal.MaterialProperty
    m = h["new_material"]("M_Deko_polster")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    m.set_editor_property("two_sided", True)          # bewusst ohne Maske: voll deckend ist für Nanite am billigsten
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    vc = h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -600)
    cu = _custom(h, m, POLSTER_HLSL.replace("//PIXEL", PIXEL_HLSL), "Moosblättchen", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -400), ""),
        ("UV", h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -900, -200), ""),
        ("Zufall", _random(h, m), ""),
        ("Tiefe", h["expr"](m, unreal.MaterialExpressionPixelDepth, -900, -500), ""),
        ("Ecke", vc, ""),
    ], [("Durch", 3), ("Rough", 1), ("AO", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Durch", P.MP_SUBSURFACE_COLOR)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(h["const1"](m, 0.3, -400, 400), "", P.MP_SPECULAR)
    # Nur die Spitzen (R nahe 1) zittern ein wenig
    spitze = _custom(h, m, "return float3(0.0, Ecke.r * Ecke.r, 0.0);", "Moosspitzen", [("Ecke", vc, "")], [], -750, 900)
    _wind_im_glas(h, m, (spitze, ""), 0.0, 0.014, WEG["polster"])
    return h["finish"](m)


def wasser_material(h, key, tex):
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    stone, radius, depth, absorb, wave, silt = WASSER[key]
    m = h["new_material"]("M_Deko_" + key)
    h["setp"](m, "used_with_nanite", True)  # der glTF-Import schaltet Nanite ein; ohne das fehlt das Material in der .exe
    m.set_editor_property("tangent_space_normal", False)
    cu = _custom(h, m, WASSER_HLSL, "Wasser in der Steinmulde", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -300), ""),
        ("Mitte", h["expr"](m, unreal.MaterialExpressionObjectPositionWS, -900, -200), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -100), ""),
        ("Blick", h["expr"](m, unreal.MaterialExpressionCameraVectorWS, -900, 0), ""),
        ("Radius", h["const1"](m, radius, -900, 80), ""),
        ("Tiefe", h["const1"](m, depth, -900, 150), ""),
        ("Schluck", h["vector_param"](m, "Schluck", absorb, -900, 220), ""),
        ("Mittel", h["const3"](m, STEIN[stone][3], -900, 330), ""),
        ("Foto", _tex_object(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, "Foto", 420), ""),
        ("Welle", h["const1"](m, wave, -900, 560), ""),
        ("Schlamm", h["const1"](m, silt, -900, 630), ""),
        ("Kamera", h["expr"](m, unreal.MaterialExpressionCameraPositionWS, -900, 700), ""),
    ], [("NormalWS", 3), ("Rough", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.5, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


def bach_material(h, tex):
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    m = h["new_material"]("M_Deko_bach")
    m.set_editor_property("tangent_space_normal", False)
    cu = _custom(h, m, BACH_HLSL, "Bach", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -300), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -200), ""),
        ("Blick", h["expr"](m, unreal.MaterialExpressionCameraVectorWS, -900, -100), ""),
        ("Tief", _uv(h, m, 0, 0), ""),
        ("Fluss", _uv(h, m, 1, 80), ""),
        ("Zeit", h["expr"](m, unreal.MaterialExpressionTime, -900, 160), ""),
        ("Fall", h["vector_param"](m, "Fall", (3.6, 7.5, 0.0), -900, 230), ""),
        ("Schluck", h["vector_param"](m, "Schluck", (1.40, 1.31, 1.85), -900, 330), ""),
        ("Foto", _tex_object(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, "Foto", 430), ""),
        ("Kamera", h["expr"](m, unreal.MaterialExpressionCameraPositionWS, -900, 580), ""),
    ], [("NormalWS", 3), ("Rough", 1), ("Glanz", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Glanz", P.MP_SPECULAR)  # 0,25 = Wasser spiegelt 2 %
    return h["finish"](m)


def fall_material(h):
    """Klares Wasser: Das Bild dahinter kommt aus der Szenenfarbe, verschoben um die Lichtbrechung, dazu Glanz und das Weiß der Luftblasen."""
    P = unreal.MaterialProperty
    m = h["new_material"]("M_Deko_wasserfall")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    h["setp"](m, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    # Vorgabe ist nach der Tiefenunschärfe: Dann schneidet das scharfe Wasser harte Zacken in unscharfe Blätter davor
    h["setp"](m, "translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    m.set_editor_property("tangent_space_normal", False)
    zeit = h["expr"](m, unreal.MaterialExpressionTime, -900, 0)
    farbe = h["expr"](m, unreal.MaterialExpressionVertexColor, -900, 100)
    cu = _custom(h, m, FALL_HLSL, "Wasserfall", [
        ("Uv", _uv(h, m, 0, -300), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -200), ""),
        ("Blick", h["expr"](m, unreal.MaterialExpressionCameraVectorWS, -900, -100), ""),
        ("Zeit", zeit, ""),
        ("Farbe", farbe, ""),
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, 300), ""),
    ], [("NormalWS", 3), ("Deckung", 1), ("Versatz", 3), ("Durch", 3), ("Rau", 1), ("Glanz", 1)])
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    # Durchsichtige Dreiecke zeichnet Unreal in Dateireihenfolge, ohne Tiefe: Der Film am Fels übermalte die Strahlen davor, von ihnen blieben
    # nur die Ränder und ein gezackter Fuß. Das Wasser schreibt darum seine Tiefe extra (Custom Depth), und nur die vorderste Lage bleibt.
    h["setp"](m, "allow_translucent_custom_depth_writes", True)
    weit = h["expr"](m, unreal.MaterialExpressionPixelDepth, -500, 500)
    vorn = h["expr"](m, unreal.MaterialExpressionSceneTexture, -500, 200)
    vorn.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
    lage = _custom(h, m, "return Weit > Vorn.r + 0.02 ? 0.0 : Deckung;", "Nur die vorderste Lage", [("Weit", weit, ""), ("Vorn", vorn, "Color"), ("Deckung", cu, "Deckung")], [], -200, 250)
    MEL.connect_material_property(lage, "", P.MP_OPACITY)
    # Verschiebung in cm auf den Bildschirm umrechnen
    schirm = _custom(h, m, SCHIRM_HLSL, "Lichtbrechung auf dem Schirm", [
        ("Versatz", cu, "Versatz"), ("Weit", weit, ""),
    ], [], -250, 420)
    nur2 = h["expr"](m, unreal.MaterialExpressionComponentMask, -120, 420)
    for k, an in zip("rgba", (True, True, False, False)):
        nur2.set_editor_property(k, an)
    MEL.connect_material_expressions(schirm, "", nur2, "")
    # Trifft der gebrochene Strahl im Bild einen Halm VOR dem Wasser, gilt das Bild ohne Brechung. Sonst stehen Fetzen des Halms im Wasser.
    # Weich übergeblendet: Mit einer harten Grenze sprang das Bild an jeder Felskante, das Wasser zerfiel in Stufen und Kästen (Lauf 4)
    tief = h["expr"](m, unreal.MaterialExpressionSceneDepth, 0, 560)
    MEL.connect_material_expressions(nur2, "", tief, "")
    ort = _custom(h, m, "return float3(lerp(GetViewportUV(Parameters), Ziel, smoothstep(-0.04, 0.10, Tief - Weit)), 0.0);", "Nichts von davor", [("Ziel", nur2, ""), ("Tief", tief, ""), ("Weit", weit, "")], [], 120, 500)
    ort2 = h["expr"](m, unreal.MaterialExpressionComponentMask, 260, 500)
    for k, an in zip("rgba", (True, True, False, False)):
        ort2.set_editor_property(k, an)
    MEL.connect_material_expressions(ort, "", ort2, "")
    bild = h["expr"](m, unreal.MaterialExpressionSceneColor, 0, 420)      # Vorgabe des Knotens: Eingang = Ort im Bild (0 bis 1)
    MEL.connect_material_expressions(ort2, "", bild, "")
    mal = h["expr"](m, unreal.MaterialExpressionMultiply, 200, 380)
    MEL.connect_material_expressions(bild, "", mal, "A")
    MEL.connect_material_expressions(cu, "Durch", mal, "B")
    MEL.connect_material_property(mal, "", P.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(cu, "Rau", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Glanz", P.MP_SPECULAR)
    wpo = _custom(h, m, FALL_WPO, "Tropfen springen", [("Uv", _uv(h, m, 0, 700), ""), ("Farbe", farbe, ""), ("Zeit", zeit, ""), ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, 800), "")], [], -500, 700)
    MEL.connect_material_property(wpo, "", P.MP_WORLD_POSITION_OFFSET)
    return h["finish"](m)


def _uv(h, m, index, y):
    t = h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -900, y)
    t.set_editor_property("coordinate_index", index)
    return t


def _pressed_to_glass(h, m):
    wp = _weltort(h, m)
    # Vorgabe = eckiges Becken; das Spiel setzt die echten Maße (UAntDekoComponent)
    cu = _custom(h, m, GLAS_HLSL, "Blätter bleiben im Glas", [
        ("P", wp, ""),
        ("GlasMin", h["vector_param"](m, "GlasMin", (-6.0, -10.0, 0.0), -900, 1000), ""),
        ("GlasMax", h["vector_param"](m, "GlasMax", (6.0, 10.0, 0.0), -900, 1100), ""),
        ("GlasR", h["scalar_param"](m, "GlasR", 0.0, -900, 1200), ""),
    ], [], -500, 950)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)


def _weltort(h, m):
    wp = h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, 900)
    try:
        wp.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Weltposition ohne Versatz nicht gesetzt: %s" % e)
    return wp


def _wind_im_glas(h, m, ecke, biege, flatter, weg=3.0):
    """Luftzug und Glas in einem Versatz. Das Spiel setzt Wind (0 = aus) und die Glasmaße (UAntDekoComponent). weg siehe WEG."""
    glas = GLAS_HLSL.replace("return float3(q - P.xy, 0.0);", "").replace("P.xy", "Q.xy")
    cu = _custom(h, m, WIND_HLSL.replace("//GLAS", glas), "Luftzug, im Glas", [
        ("P", _weltort(h, m), ""),
        ("Ecke", ecke[0], ecke[1]),
        ("Zeit", h["expr"](m, unreal.MaterialExpressionTime, -900, 1300), ""),
        ("Wind", h["scalar_param"](m, "Wind", 1.0, -900, 1350), ""),
        ("Biege", h["const1"](m, biege, -900, 1400), ""),
        ("Flatter", h["const1"](m, flatter, -900, 1450), ""),
        ("GlasMin", h["vector_param"](m, "GlasMin", (-6.0, -10.0, 0.0), -900, 1000), ""),
        ("GlasMax", h["vector_param"](m, "GlasMax", (6.0, 10.0, 0.0), -900, 1100), ""),
        ("GlasR", h["scalar_param"](m, "GlasR", 0.0, -900, 1200), ""),
    ], [], -500, 950)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    # Nanite blendet Gruppen von Dreiecken einzeln aus und muss wissen, wie weit sie sich höchstens bewegen
    h["setp"](m, "max_world_position_offset_displacement", weg)


def pflanzen_material(h, key, tex):
    """Voll deckend geschnittene Pflanze (biotop_backen.py): Foto, gebackenes Licht zwischen den Halmen, Gegenlicht, Luftzug."""
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    (dunkel, hell, satt, welk), durch, biege, flatter = PFLANZE[key]
    m = h["new_material"]("M_Deko_" + key)
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    if durch > 0:
        m.set_editor_property("two_sided", True)
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    col = _sample(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, -300)
    nor = _sample(h, m, tex["normal"], S.SAMPLERTYPE_NORMAL, 0)
    mask = _sample(h, m, tex["maske"], S.SAMPLERTYPE_MASKS, 600)
    vc = h["expr"](m, unreal.MaterialExpressionVertexColor, -1300, -400)
    ecke = (vc, "R")
    if durch > 0.5:      # niedrige Pflanzen fehlen in der Strahlen-Szene (ant.gras.strahlen 0), darum unten etwas dunkler
        ecke = (_custom(h, m, "return pow(saturate(E), 1.35);", "Schatten im Büschel", [("E", vc, "R")], [], -900, -420), "")
    base = (_custom(h, m, FARBE_HLSL, "Natürliche Farbe", [
        ("Foto", col, "RGB"),
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -500), ""),
        ("Zufall", _random(h, m), ""),
        ("Ecke",) + ecke,
        ("A", h["const3"](m, dunkel, -1100, 150), ""),
        ("B", h["const3"](m, hell, -1100, 220), ""),
        ("Satt", h["const1"](m, satt, -1100, 290), ""),
        ("Welk", h["const1"](m, welk, -1100, 360), ""),
    ], [], -600, -300), "")
    if key in ("halm", "gras"):
        base = (_custom(h, m, ADERN_HLSL, "Längsadern", [
            ("Farbe", base[0], base[1]), ("Quer", vc, "A"), ("Laengs", vc, "G"), ("Zufall", _random(h, m), ""),
            ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -700, -550), ""), ("Weit", h["expr"](m, unreal.MaterialExpressionPixelDepth, -700, -450), "")], [], -480, -300), "")
    if key in LAUBNETZ:
        base, relief = _laubnetz(h, m, key, base, nor)
    MEL.connect_material_property(base[0], base[1], P.MP_BASE_COLOR)
    if key in ("halm", "gras"):      # volle Stärke riffelt die schmalen Halme quer wie Raupen
        flach = _custom(h, m, "return normalize(float3(N.xy * 0.3, max(N.z, 0.2)));", "Halme glatter", [("N", nor, "RGB")], [], -600, 0)
        MEL.connect_material_property(flach, "", P.MP_NORMAL)
    elif key in LAUBNETZ:
        MEL.connect_material_property(relief[0], relief[1], P.MP_NORMAL)
    else:
        MEL.connect_material_property(nor, "RGB", P.MP_NORMAL)
    MEL.connect_material_property(vc, "R", P.MP_AMBIENT_OCCLUSION)
    if key in MATT:      # sonst spiegeln flache Halme und Blätter den Himmel milchig wie Folie
        matt = _custom(h, m, "return 0.50 + 0.45 * R;", "Halme matt", [("R", mask, "G")], [], -500, 600)
        MEL.connect_material_property(matt, "", P.MP_ROUGHNESS)
    else:
        MEL.connect_material_property(mask, "G", P.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.2 if key in MATT else 0.3, -400, 400), "", P.MP_SPECULAR)
    if durch > 0:
        if key == "wedel":      # Adern sind dicker: im Gegenlicht dunkel vor dem hellen Blatt (Dicke in der Maske, farn_backen.py)
            base = _mul(h, m, base, (mask, "B"), -500, 700)
        thru = _mul(h, m, base, (h["const3"](m, (0.68 * durch, 0.82 * durch, 0.32 * durch), -600, 700), ""), -400, 650)
        MEL.connect_material_property(thru[0], thru[1], P.MP_SUBSURFACE_COLOR)
    _wind_im_glas(h, m, (vc, ""), biege, flatter, WEG.get(key, 3.0))
    return h["finish"](m)


def fels_material(h, key, tex, stein):
    """stein = Bilder von T_Stein_fels für die feine Struktur ganz nah."""
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    m = h["new_material"]("M_Deko_" + key)
    m.set_editor_property("tangent_space_normal", False)
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    col = _sample(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, -300)
    nor = _sample(h, m, tex["normal"], S.SAMPLERTYPE_NORMAL, 0)
    welt = h["expr"](m, unreal.MaterialExpressionTransform, -900, 0)      # Vorgabe: von der Tangente in die Welt
    welt.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT)
    welt.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    _connect(h, nor, "RGB", welt, "")
    cu = _custom(h, m, FELS_HLSL.replace("//PIXEL", PIXEL_HLSL), "Fels", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -500), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -450), ""),
        ("Scharf", col, "RGB"),
        ("Foto", _tex_object(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, "Foto", 700), ""),
        ("UV", h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -900, -350), ""),
        ("Ton", h["const3"](m, FELS[key], -1100, 150), ""),
        ("Ecke", h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -600), ""),
        ("Tiefe", h["expr"](m, unreal.MaterialExpressionPixelDepth, -900, -400), ""),
        ("Nah", welt, ""),
        ("Stein", _tex_object(h, m, stein["farbe"], S.SAMPLERTYPE_COLOR, "Stein", 400), ""),
        ("Relief", _tex_object(h, m, stein["normal"], S.SAMPLERTYPE_LINEAR_COLOR, "Relief", 550), ""),
    ], [("NormalWS", 3), ("Rough", 1), ("AO", 1)], -600, -300)
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(h["const1"](m, 0.35, -400, 400), "", P.MP_SPECULAR)
    return h["finish"](m)


def scan_material(h, key, tex):
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    ton, satt, moos = SCAN[key]
    m = h["new_material"]("M_Deko_" + key)
    m.set_editor_property("tangent_space_normal", False)
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "used_with_nanite", True)
    welt = h["expr"](m, unreal.MaterialExpressionTransform, -900, 0)
    welt.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT)
    welt.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    _connect(h, _sample(h, m, tex["normal"], S.SAMPLERTYPE_NORMAL, 0), "RGB", welt, "")
    cu = _custom(h, m, SCAN_HLSL.replace("//PIXEL", PIXEL_HLSL), "Scan", [
        ("P", h["expr"](m, unreal.MaterialExpressionWorldPosition, -900, -500), ""),
        ("N", h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -900, -450), ""),
        ("Foto", _sample(h, m, tex["farbe"], S.SAMPLERTYPE_COLOR, -300), "RGB"),
        ("Maske", _sample(h, m, tex["maske"], S.SAMPLERTYPE_MASKS, 600), "RGB"),
        ("Ton", h["const3"](m, ton, -1100, 150), ""),
        ("Satt", h["const1"](m, satt, -900, 200), ""),
        ("Moos", h["const1"](m, moos, -900, 250), ""),
        ("Korn", h["const1"](m, 0.0 if key == "stamm" else 1.0, -900, 280), ""),
        ("Zufall", _random(h, m), ""),
        ("Ecke", h["expr"](m, unreal.MaterialExpressionVertexColor, -900, -600), ""),
        ("Tiefe", h["expr"](m, unreal.MaterialExpressionPixelDepth, -900, -400), ""),
        ("Nah", welt, ""),
    ], [("NormalWS", 3), ("Rough", 1), ("AO", 1)], -600, -300)
    MEL.connect_material_property(cu, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", P.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "AO", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(cu, "NormalWS", P.MP_NORMAL)
    MEL.connect_material_property(h["const1"](m, 0.35, -400, 400), "", P.MP_SPECULAR)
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


def _keep_tiny_triangles(h, mesh):
    """Unreal wirft beim Bauen winzige Dreiecke weg ("Remove Degenerates"): Krümel unter 1 mm bekämen Löcher."""
    try:
        sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        b = sub.get_lod_build_settings(mesh, 0)
        b.set_editor_property("remove_degenerates", False)
        sub.set_lod_build_settings(mesh, 0, b)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Kleine Dreiecke von %s nicht gesichert: %s" % (mesh.get_name(), e))


def _nanite(h, mesh, duenn=False, an=True):
    try:
        s = mesh.get_editor_property("nanite_settings")
        s.set_editor_property("enabled", an)
        s.set_editor_property("position_precision", 11)  # 1/2048 cm, sonst werden kleine Krümel zackig
        if duenn:  # Blättchen: beim Vereinfachen Fläche erhalten, sonst wird Moos aus der Entfernung schütter
            try:
                s.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
            except Exception:  # noqa: BLE001 – ältere Unreal-Fassung
                h["setp"](s, "preserve_area", True)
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
    extra = os.path.join(raw, "bach.json")  # Felsstufe und Wasserfall (Tools/Deko/bach_backen.py)
    if os.path.isfile(extra):
        with open(extra, "r", encoding="utf-8") as f:
            info.update(json.load(f))
    if not EAL.does_directory_exist(DEKO):
        EAL.make_directory(DEKO)
    mats, fotos = {}, {}
    try:
        wurzel_material(h)
    except Exception as e:  # noqa: BLE001
        h["warn"]("M_Deko_wurzel fehlgeschlagen: %s" % e)

    def foto(satz):
        """Jeden Satz nur einmal holen: ein zweiter Import löscht den ersten, und dessen Material verliert seine Bilder."""
        if satz not in fotos:
            # Altes Material zuerst weg: Hängt es schon an einer geladenen Pflanze, rechnet Unreal es sonst noch einmal ohne
            # Bilder ("Missing input texture" bei M_Deko_trieb)
            for alt in ("M_Deko_" + satz,) + (("M_Deko_triebblatt",) if satz == "trieb" else ()):
                if EAL.does_asset_exist(h["MATS"] + "/" + alt):
                    EAL.delete_asset(h["MATS"] + "/" + alt)
            tex = {}
            for part, kind in (("farbe", "color"), ("normal", "normal"), ("maske", "linear")):
                n = "T_Deko_%s_%s" % (satz, part)
                tex[part] = h["import_texture"](os.path.join(raw, n + ".jpg"), n, kind)
            fotos[satz] = tex
        return fotos[satz]

    for key in SETS:
        try:
            tex = foto(key)
            mats[key] = deko_material(h, key, tex)
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko-Material %s fehlgeschlagen: %s" % (key, e))
        yield 3
    for key, spec in STEIN.items():
        try:
            tex = {}
            for part, kind in (("farbe", "color"), ("normal", "vector"), ("maske", "linear")):
                n = "%s_%s" % (spec[0], part)
                tex[part] = h["import_texture"](os.path.join(raw, n + ".jpg"), n, kind)
                # Unreal lädt Fotos nach der Größe des Gegenstands im Bild nach; diese liegen in Weltmaßen darauf, winzige
                # Krümel bekamen so nur eine verwaschene Stufe (glatt wie Knete)
                h["setp"](tex[part], "never_stream", True)
            mats[key] = stein_material(h, key, tex)
            for w, ws in WASSER.items():
                if ws[0] == key:
                    mats[w] = wasser_material(h, w, tex)
            if key == "felsen":
                mats["bachfels"] = stein_material(h, "bachfels", tex)
                mats["bach"] = bach_material(h, tex)
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko-Material %s fehlgeschlagen: %s" % (key, e))
        yield 5
    korn = {}
    for key in list(PFLANZE) + list(FELS) + list(SCAN):
        try:
            if key in FELS and not korn:
                for part, kind in (("farbe", "color"), ("normal", "vector")):
                    n = "T_Stein_fels_" + part
                    korn[part] = h["import_texture"](os.path.join(raw, n + ".jpg"), n, kind)
                    h["setp"](korn[part], "never_stream", True)
            tex = foto("trieb" if key == "triebblatt" else key)
            if key in SCAN:
                for t in tex.values():
                    h["setp"](t, "never_stream", True)
                mats[key] = scan_material(h, key, tex)
            elif key in FELS:
                for t in tex.values():
                    h["setp"](t, "never_stream", True)
                mats[key] = fels_material(h, key, tex, korn)
            else:
                mats[key] = pflanzen_material(h, key, tex)
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko-Material %s fehlgeschlagen: %s" % (key, e))
        yield 2
    for key, bauen in (("korn", korn_material), ("flechte", flechte_material), ("polster", polster_material), ("wasserfall", fall_material)):
        try:
            mats[key] = bauen(h)
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko-Material %s fehlgeschlagen: %s" % (key, e))
    yield 3
    done = 0
    for name in sorted(info):
        try:
            mesh = import_mesh(h, os.path.join(raw, name + ".glb"), name)
            key = info[name]["textur"]
            zwei = info[name].get("textur2")      # zweiter Stoff (Nadeln), am Namen des Platzhalters "Deko2" erkannt
            if zwei:
                namen = [str(x.get_editor_property("material_slot_name")) for x in mesh.get_editor_property("static_materials")]
                b = next((i for i, x in enumerate(namen) if "Deko2" in x), 1)
                mesh.set_material(b, mats[zwei])
                mesh.set_material(1 - b, mats[key])
            elif key in mats:
                mesh.set_material(0, mats[key])
            _keep_tiny_triangles(h, mesh)
            if key in STEIN or key in PFLANZE or key in FELS or key in SCAN or key in ("bachfels", "rinde", "zweig", "stiel", "wurzel", "korn", "polster", "flechte"):
                _nanite(h, mesh, key == "polster" or key in PFLANZE)
            elif key == "wasserfall":
                _nanite(h, mesh, an=False)      # durchscheinend geht mit Nanite nicht, der Import schaltet es sonst von selbst ein
            _check_size(h, name, mesh, info[name])
            done += 1
        except Exception as e:  # noqa: BLE001
            h["warn"]("Deko %s fehlgeschlagen: %s" % (name, e))
        yield 2
    if EAL.does_directory_exist(IMPORT):
        EAL.delete_directory(IMPORT)
    h["log"]("Deko: %d von %d Formen importiert" % (done, len(info)))
    yield 10
