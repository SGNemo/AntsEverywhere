# -*- coding: utf-8 -*-
"""
Materialien der Lebewesen (Thread "Ameisen in Unreal darstellen"). Wird von ae_aufbau.py aufgerufen: build(h).

  M_AmeisePanzer  Ameisen (Arbeiterin, Königin, Jungtiere, ferne Formen): schwarzbraun, blank mit kleinen scharfen
                  Glanzlichtern, die Härchen, Nähte und Staub unterbrechen, Beine/Fühler/Mandibeln etwas heller rötlich, Facettenaugen glänzend schwarz,
                  Borsten hell goldbraun, frisch geschlüpfte Tiere hell graubraun, voller Kropf zeigt die hellen
                  Gelenkhäute zwischen den Hinterleibsplatten.
  M_AmeiseBrut    Eier (glänzend weißlich), Larven (weiß, Darm schimmert durch, wenn sie gefüttert sind),
                  Kokons (beige-braun, matt, schwarzer Kotfleck an einem Ende) – durchscheinend (Subsurface).
                  Dieselbe Rechnung zeigt (Stadium 4..7) Blattläuse, Beutestücke, Kotflecken und Schimmel.
  M_AmeiseHonig   Honigtropfen: bernsteinfarben, glasklar glänzend, durchscheinend; mit Instanz-Daten 0 = 1 Wasser.
  M_AmeiseKruemel Getragener Erdkrümel: Körner in Erdfarben, einzelne helle Quarzkörner, dunkle Fugen.
  M_AmeiseFluegel Flügel der Jungköniginnen und Männchen: durchsichtig grau, braune Adern.

Eingänge aus C++ (UAntCreaturesComponent, Formen aus AntMeshKit):
  Ecken-Farbe   R = Gelenkhaut / Darm / Kotfleck, G = Auge, B = Borste, A = Körperteil: 0 Hinterleib, 0.1 Brust, 0.2 Kopf, 0.7 Kiefer, 0.8 Geißel, 1 Beine/Schaft (Brut: Kopfkapsel)
  Instanz-Daten (PerInstanceCustomData)
     Ameisen  0 = Jungtier 0..1, 1 = Kropf 0..1, 2 = Zufall 0..1, 3 = Art (0 Arbeiterin, 1 Königin, 2 Männchen, 3 fremd)
     Brut     0 = Futter der Larve / Zerfall 0..1, 1 = Alter, 2 = Zufall,
              3 = Art (1 Ei, 2 Larve, 3 Puppe, 4 Blattlaus, 5 Beute, 6 Kot, 7 Schimmel)
Die gleiche Rechnung steht als Nachbau in Tools/AntVisLab/web/page.html (Vorschaubilder ohne Unreal).
"""
import unreal

MEL = unreal.MaterialEditingLibrary

# Hinweis: AntVisLab (web/page.html) liest CUTICLE_HLSL und BROOD_HLSL aus dieser Datei und übersetzt sie nach GLSL. Darum nur einfache
# Ausdrücke: Kommazahlen immer mit Punkt (2.0 statt 2), keine eigenen Funktionen, keine Unreal-Befehle.
RAUSCHEN = r"""
// weiches Rauschen in zwei Größen (gross, 0..1) mit seiner Steigung (steig, je Einheit von q); Eingang r = q * dichte
float gross = 0.0, amp = 0.62;
float3 steig = float3(0.0, 0.0, 0.0);
for (int o = 0; o < 2; o++)
{
    float3 c0 = floor(r), t = r - c0;
    float3 dt = 6.0 * t * (1.0 - t) * dichte;
    t = t * t * (3.0 - 2.0 * t);
    for (int k = 0; k < 8; k++)
    {
        float3 e = float3(float(k & 1), float((k >> 1) & 1), float((k >> 2) & 1));
        float3 w = lerp(1.0 - t, t, e), dw = (e * 2.0 - 1.0) * dt;
        float zahl = amp * frac(sin(dot(c0 + e, float3(12.99, 78.23, 37.72))) * 4375.85);
        gross += zahl * w.x * w.y * w.z;
        steig += zahl * float3(dw.x * w.y * w.z, w.x * dw.y * w.z, w.x * w.y * dw.z);
    }
    r = r * 3.7 + 5.3; dichte *= 3.7; amp = 0.38;
}
"""

RELIEF = r"""
// Steigung der Höhe (hang, je Einheit von q) -> Normale im Raum. Nur q und die Lage werden über den Bildschirm abgeleitet, beide sind
// glatt; die Höhe selbst abzuleiten gäbe ein Muster aus 2x2 Bildpunkten.
float3 px1 = ddx(WP), px2 = ddy(WP), r1 = cross(px2, NW), r2 = cross(NW, px1);
float det = dot(px1, r1);
Nor = normalize(abs(det) * NW - (dot(hang, ddx(q)) * r1 + dot(hang, ddy(q)) * r2) * (det < 0.0 ? -1.0 : 1.0) + NW * 1e-12);
"""

KRUEMEL_HLSL = r"""
// Getragener Krümel: feuchte Erde. VR = Farbe des Korns, VG = Fuge, D2 = Zufall je Krümel
float3 q = LP * 40.0 + D2 * 17.0;
float3 r = q; float dichte = 1.0;
RAUSCHEN
float hell = smoothstep(0.62, 0.95, VR) * smoothstep(0.38, 0.56, gross); // einzelne Quarzkörner
float3 erde = lerp(float3(0.030, 0.018, 0.010), float3(0.115, 0.070, 0.036), saturate(VR * 0.7 + gross * 0.6 - 0.15));
float3 c = lerp(erde, float3(0.27, 0.21, 0.14), hell * 0.8) * (0.85 + 0.3 * D2);
c *= (1.0 - 0.55 * VG) * (0.65 + 0.6 * gross);
Rough = lerp(0.94, 0.55, hell) - 0.10 * VG;
float3 hang = steig * 0.0016 * (1.0 - 0.6 * hell);
RELIEF
return c;
"""

# Die Wörter RAUSCHEN und RELIEF im Text unten werden durch die Stücke oben ersetzt (_code, in der Vorschau render.mjs).
# Panzer mit zweiter Glanzschicht (Clear Coat) für die blanken Stellen. Falls sie am PC falsch aussieht oder zu viel kostet: False, dann
# übernimmt die einfache Oberfläche den Glanz (eine Rauheit, etwas weniger echt).
ZWEITER_GLANZ = True

CUTICLE_HLSL = r"""
// Lasius niger: schwarzbraun; Beine, Fühler, Mandibeln rotbraun. Farben, Glanz und Struktur wie die Film-Ameisen (Tools/IntroLab/kino)
float bein = smoothstep(0.35, 0.65, VA), haar = smoothstep(0.3, 0.6, VB), auge = smoothstep(0.15, 0.85, VG); // Augenrand läuft weich in den Panzer
// Scan-Kopf: Augenrand als gerechnetes Oval (an die Form angepasst). Aus den Ecken des Netzes gefärbt war er ausgefranst wie ein Aufkleber
float3 ap = float3(abs(LP.y), LP.z, LP.x) - float3(0.0390, 0.0058, -0.0098);
float2 av = float2(dot(ap, float3(0.12, -0.293, -0.948)) / 0.0131, dot(ap, float3(-0.489, 0.814, -0.313)) / 0.0108);
float aufKopf = step(0.225, VA) * step(VA, 0.275) * (1.0 - haar), ad = max(length(av), 0.001), aw = max(fwidth(ad), 0.02);
float aNah = aufKopf * step(-0.009, dot(ap, float3(0.864, 0.50, -0.045)));
auge = lerp(auge, aNah * smoothstep(1.0 + aw, 1.0 - aw, ad), aufKopf);
float augRand = aNah * smoothstep(0.90, 1.04, ad) * smoothstep(1.26, 1.05, ad); // schmale Furche rund ums Auge
// Körperteil aus Alpha (MK_Baked): 0 Hinterleib, 0.1 Brust, 0.2 Kopf, 0.7 Kiefer, 0.8 Geißel, 1 Bein
float brust = step(0.05, VA) * step(VA, 0.15), kopf = step(0.15, VA) * step(VA, 0.35), kiefer = step(0.6, VA) * step(VA, 0.75), geissel = step(0.75, VA) * step(VA, 0.9);
float leib = step(VA, 0.05);                                        // Hinterleib: ein zusammenhängender seidiger Schimmer, keine zerfransten Glanzflecken
float3 q = lerp(LP, LP * float3(0.16, 0.013, 0.013), step(0.5, VA)); // Stab-Teile haben Länge 1: zurück auf ungefähr cm
q = lerp(q, LP * 0.0388, kiefer); // AP_JawLength
float px = max(length(ddx(q)), length(ddy(q)));                     // cm je Bildpunkt: feine Struktur nur, wo man sie auflöst

// Farbwolken, Wachs und leichte Unebenheit des Panzers
float dichte = 52.0;
float3 r = q * dichte + D2 * 31.0;
RAUSCHEN
float glatt = (1.0 - haar) * (1.0 - auge);
float3 hang = steig * 0.00009 * (1.0 - 0.75 * leib) * (1.0 - 0.60 * brust) * saturate(1.4 - px / 0.0030) * glatt;
// flache Dellen: echter Panzer ist nie glatt wie eine Kugel, das Licht läuft in unregelmäßigen Flecken darüber (nur Rumpf und Kopf)
float3 k1 = float3(170.0, 260.0, -140.0), k2 = float3(-310.0, 150.0, 330.0), k3 = float3(420.0, -370.0, 240.0);
float p1 = dot(q, k1) + D2 * 40.0 + gross * 2.0, p2 = dot(q, k2) + D2 * 23.0, p3 = dot(q, k3) + 1.7 + gross * 3.0;
float scan = step(0.225, VA) * step(VA, 0.275) * (1.0 - haar);        // Kopf aus dem 3D-Scan: Härchen laufen auch am Gesicht nach vorn, sonst kreuzen sich zwei Richtungen
float beule = (1.0 - 0.7 * kiefer) * (1.0 - 0.55 * scan);                                   // Kiefer sind glatte Platten, keine Beutel
hang *= beule; hang += beule * (cos(p1) * k1 + 0.7 * cos(p2) * k2 + 0.4 * cos(p3) * k3) * 0.000060 * (1.0 - 0.72 * kopf) * (1.0 - 0.86 * leib) * (1.0 - 0.88 * brust) * saturate(1.4 - px / 0.0040) * glatt * (1.0 - bein);
// Plattennähte der Brust (Seite): schmale Furchen in der Neigung statt im Netz, dort verschwinden sie beim Vereinfachen
float seite1 = smoothstep(0.007, 0.012, abs(LP.y)) * brust * (1.0 - haar) * smoothstep(-0.0125, -0.0105, LP.z), fuge = 0.0, fNah = saturate(1.8 - px / 0.0012);
float4 n1 = float4((LP.x - 0.0340 + 0.30 * LP.z + 14.0 * LP.z * LP.z + 0.0006 * sin(LP.z * 900.0)) / 0.0024, (LP.x - 0.0045 - 0.40 * LP.z + 0.0005 * sin(LP.z * 1100.0)) / 0.0024, (LP.z + 0.0040 + 0.16 * LP.x + 0.0005 * sin(LP.x * 800.0)) / 0.0022, (LP.z + 0.0062 - 0.10 * LP.x) / 0.0020);
float4 nt = exp(-n1 * n1) * seite1 * fNah * float4(1.0, 1.0, smoothstep(-0.002, -0.008, LP.x), smoothstep(0.006, 0.010, LP.x) * smoothstep(0.034, 0.030, LP.x));
fuge = saturate(nt.x + nt.y + nt.z + 0.8 * nt.w);
hang += (nt.x * n1.x * float3(1.0, 0.0, 0.30) + nt.y * n1.y * float3(1.0, 0.0, -0.40) + nt.z * n1.z * float3(0.16, 0.0, 1.0) + nt.w * n1.w * float3(-0.10, 0.0, 1.0)) * -1.25;
// Fühlergruben des Kopfs: flache Mulde, in der der Schaft gelenkig sitzt (Lage wie socket in AntPose.cpp; der Scan-Kopf mit VA 0.25 hat sie in der Form)
float3 gq = float3(LP.x - 0.0186, abs(LP.y) - 0.0176, LP.z - 0.0212);
float gd = max(length(gq), 0.0001), gemalt = step(0.15, VA) * step(VA, 0.225) * (1.0 - haar), grube = gemalt * smoothstep(0.0085, 0.0050, gd);
hang -= gq / gd * float3(1.0, sign(LP.y), 1.0) * 0.55 * gemalt * smoothstep(0.0085, 0.0065, gd) * smoothstep(0.0035, 0.0055, gd);

// Anliegende Behaarung (Pubeszenz): feine Härchen dicht am Panzer, nach hinten gestrichen, in zwei Lagen (kurz und dicht, lang und dünner
// gesät), leicht gekreuzt, verwirbelt, in Büscheln mit kahlen Stellen. Dazu die Facetten der Augen (17 µm). Ohne Härchen sieht der Panzer
// nach glattem Plastik aus. Gerechnet auf der Ebene, die der Fläche am nächsten liegt: so bleiben es überall Striche, nie Punkte.
// Härchen in Stufen: je weiter weg, desto gröber (Faktor 0,6 je Stufe), damit man sie aus der üblichen Entfernung noch als Striche sieht. Früher
// wurden sie dort zu verwischten Flecken, und der Panzer wirkte wie Plastik. Immer zwei Stufen gemischt, so springt beim Zoomen nichts
float stufe = clamp(log2(px / 0.00020) * 1.357, 0.0, 2.5) * (1.0 - auge), st0 = floor(min(stufe, 2.499)), stF = stufe - st0;
float fein = saturate(1.5 - px / 0.00040) * (1.0 - haar);
float nah = saturate(1.5 - px * pow(0.6, stufe) / lerp(0.00034 + 0.00010 * leib, 0.0007, auge)) * (1.0 - haar), strich = 0.0;
float bueschel = 0.5 + 0.28 * sin(p1 * 1.9 + 1.3 * sin(p2 * 0.8)) + 0.22 * sin(p3 * 1.6 + 2.0 * gross);
float dicht = saturate(0.30 + 0.75 * bueschel) * lerp(lerp(0.70, 1.0, saturate(gross * 1.5 - 0.25)), 1.25, leib) * (1.0 - 0.5 * VR * (1.0 - bein));
float3 fl = cross(ddx(q), ddy(q)); fl = fl * fl;
float quer = lerp(step(fl.y + fl.z, fl.x), step(0.046, LP.x) * step(LP.z, 0.0135), scan) * (1.0 - bein), hoch = step(fl.y, fl.z);
float3 achse = lerp(float3(1.0, 0.0, 0.0), float3(0.0, 0.0, 1.0), quer);
float3 seite = lerp(lerp(float3(0.0, 0.0, 1.0), float3(0.0, 1.0, 0.0), hoch), float3(0.0, 1.0, 0.0), quer);
float lang = dot(q, achse), breit = dot(q, seite);
if (nah > 0.01)
{
    // Flache Grübchen (rund 12 bis 25 µm, fleckig verteilt): brechen jedes Glanzlicht in viele kleine Punkte, sonst wirkt der Panzer lackiert
    float3 u1 = float3(0.80, 0.60, 0.0), u2 = float3(-0.36, 0.48, 0.80), u3 = float3(0.48, -0.64, 0.60); // gedreht, sonst sieht man das Raster
    float3 kr = float3(dot(q, u1), dot(q, u2), dot(q, u3)) * lerp(1150.0, 1350.0, kopf) + D2 * 13.0, kc = floor(kr), kt = kr - kc, kd = 6.0 * kt * (1.0 - kt), korn = float3(0.0, 0.0, 0.0);
    kt = kt * kt * (3.0 - 2.0 * kt);
    for (int k = 0; k < 8; k++)
    {
        float3 e3 = float3(float(k & 1), float((k >> 1) & 1), float((k >> 2) & 1));
        float3 kw = lerp(1.0 - kt, kt, e3), kg = (e3 * 2.0 - 1.0) * kd;
        korn += frac(sin(dot(kc + e3, float3(12.99, 78.23, 37.72))) * 4375.85) * float3(kg.x * kw.y * kw.z, kw.x * kg.y * kw.z, kw.x * kw.y * kg.z);
    }
    hang += (u1 * korn.x + u2 * korn.y + u3 * korn.z) * 0.20 * (1.0 - 0.75 * leib) * (1.0 - 0.60 * brust) * lerp(1.0, 0.45 + 0.55 * bueschel, kopf) * (1.0 - 0.45 * scan) * (1.0 - 0.5 * kiefer) * fein * (1.0 - auge) * (1.0 - 0.8 * bein * (1.0 - kiefer));
    float wirbel = (sin(lang * 38.0 + breit * 45.0 + D2 * 9.0) + 0.5 * sin(p2 * 0.35)) * 0.0030;
    for (int m = 0; m < 8; m++)
    {
        float lage = float(m >> 2);
        float nr = st0 + lage, sk = pow(0.6, nr), anteil = lerp(lerp(1.0 - stF, max(stF, step(st0, 0.5)), lage), 1.0, auge);
        float2 ma = lerp(float2(420.0, 2700.0) * sk, float2(690.0, 797.0), auge); // Augen: Sechseck-Raster
        float schraeg = lerp(0.12 - 0.52 * frac(nr * 0.5), 0.0, auge);
        float2 z = float2(lang, breit + (wirbel + lang * schraeg) * (1.0 - auge)) * ma + nr * float2(17.3, 41.7) * (1.0 - auge);
        z.x += 0.5 * z.y * auge;
        float2 e = floor(z - 0.5) + float2(float(m & 1), float((m >> 1) & 1));
        float3 h = frac(sin(float3(dot(e, float2(127.1, 311.7)), dot(e, float2(269.5, 183.3)), dot(e, float2(113.5, 271.9)))) * 43758.55);
        float2 v = z - (e + 0.5 + (h.xy - 0.5) * lerp(0.85, 0.06, auge));
        v.x -= 0.5 * v.y * auge;
        v.y += (v.x * (h.y - 0.5) * 1.5 + v.x * v.x * (h.x - 0.5) * 1.2) * (1.0 - auge); // jedes etwas anders gedreht und gebogen
        float2 vs = v * lerp(float2(1.0, 1.55 + 0.7 * h.x), float2(1.0, 0.866), auge);
        float d = max(length(vs), 0.0001);
        // Härchen: schmaler, spitz zulaufender Rücken; manche fehlen (Büschel, kahle Flecken). Auge: jede Zelle eine kleine Linse
        float w = saturate((0.55 - d) / 0.40) * step(h.z, dicht * lerp(1.0, 0.75, lage));
        float ein = w * w * (3.0 - 2.0 * w) * (1.0 - auge) * (0.6 + 0.4 * h.y) * anteil * (1.0 - 0.10 * stufe);
        strich = max(strich, ein);
        float2 rueck = -6.0 * w * (1.0 - w) / 0.40 * vs / d * lerp(0.000015, 0.000008, bein) / sk * anteil;
        float2 linse = -2.0 * vs * 0.00007 * step(d, 0.55) * (1.0 - lage);
        float2 g1 = nah * lerp(rueck * (1.0 + 0.5 * leib), linse, auge) * ma;
        hang += achse * g1.x + seite * g1.y;
    }
}
// Schlieren: langgezogene, leicht verwirbelte Streifen, mal blanker, mal matter
float schlier = sin(breit * 640.0 + 2.2 * sin(lang * 75.0 + p2 * 0.35) + gross * 7.0) * sin(breit * 270.0 - lang * 60.0 + 1.6 * sin(p1 * 0.7));
schlier *= saturate(1.5 - px / 0.0025) * glatt * (1.0 - bein);
RELIEF
// nach Makrofotos: warm schwarzbraun, stellenweise rotbraun durchscheinend. Beine zweifarbig: VR ist dort die
// Helligkeit (Tools/AntForm/backen.py), 0 = schwarzbraune Mitte von Schenkel und Schiene, 1 = gelbbraunes Gelenk und Fuß
// Werte nach PC-Runde 14 halbiert: das Licht im Spiel ist viel heller als in der Vorschau, dort war der Panzer braun statt fast schwarz
float3 body = lerp(float3(0.0050, 0.0032, 0.0023), float3(0.0150, 0.0070, 0.0036), saturate(gross * 2.0 - 0.75) * 0.22); // fast gleichmäßig schwarzbraun, Flecken wirken wie lackiertes Holz
body *= 0.60 + float3(0.10, 0.05, 0.02) * leib + float3(0.30, 0.17, 0.08) * brust;    // nach PC-Runde 26: im Spiel sah der Panzer aus wie Schokolade. Echte Tiere sind fast schwarz, hell sind nur ihre Härchen
float maul = kopf * smoothstep(0.018, 0.044, LP.x);
body = lerp(body, float3(0.0112, 0.0054, 0.0030) * lerp(0.7, 1.3, gross) * lerp(1.0, 1.5, scan * smoothstep(0.038, 0.052, LP.x)), maul * 0.8); // zum Maul hin nur ein Hauch Rotbraun: Lasius niger ist auch vorn dunkel
// Königin (D3 = 1): jede etwas anders, alles aus ihrem Zufall D2: fast schwarz bis warm braun, Plattenränder schmal und dunkel bis breit
// und honigbraun, Beine dunkel bis bernstein, mehr oder weniger blank
float fem = saturate(1.0 - abs(D3 - 1.0) * 4.0) * (1.0 - auge) * (1.0 - haar);
float kTon = D2, kRand = frac(D2 * 7.31 + 0.23), kBein = saturate(0.6 * D2 + 0.4 * frac(D2 * 17.7)), kGlanz = frac(D2 * 41.3);
body = lerp(body, lerp(float3(0.0045, 0.0033, 0.0026), float3(0.0170, 0.0088, 0.0048), kTon) * lerp(0.75, 1.30, gross), fem);
float hell = lerp(VR, 0.58, geissel); // die Geißel ist ringsum gleich gefärbt, sonst wirkt sie wie eine Perlenkette
float3 limb = lerp(float3(0.0055, 0.0036, 0.0026), float3(0.0165, 0.0092, 0.0048), smoothstep(0.0, 0.42, hell));
limb = lerp(limb, float3(0.036, 0.0180, 0.0080), smoothstep(0.12, 1.0, hell) * 0.80) * lerp(0.70, 1.25, gross) * (1.0 + 0.9 * Fr);
limb *= lerp(float3(1.0, 1.0, 1.0), lerp(float3(0.75, 0.75, 0.80), lerp(float3(3.2, 2.4, 1.7), float3(1.8, 1.7, 1.4), smoothstep(0.0, 0.8, VR)), kBein), fem);
// Kiefer: am Ansatz dunkel rotbraun, in der Mitte rötlich durchscheinend, der gezähnte Rand fast schwarz
float3 zange = lerp(float3(0.0056, 0.0034, 0.0024), float3(0.0135, 0.0062, 0.0037), smoothstep(0.05, 0.55, LP.x)); // nach PC-Runde 23: im hellen Spiellicht stand sonst eine rote Lippe unter dem Kopf
zange = lerp(zange, float3(0.0030, 0.0018, 0.0014), max(0.8 * smoothstep(0.55, 0.85, LP.x), 0.95 * (1.0 - smoothstep(0.02, 0.20, VR)))) * lerp(0.62, 1.00, gross) * (1.0 + 0.4 * Fr);
// Längsriefen und Flecken wie auf Makrofotos: ohne sie wirken die Kiefer im Spiel wie eine glatte Lippe
float rw = LP.y * 90.0 + 5.0 * LP.x * LP.x + 1.1 * sin(LP.x * 9.0 + LP.y * 13.0) + gross * 2.0;
float riefe = 0.65 * sin(rw) + 0.35 * sin(rw * 2.3 + 1.7 * sin(LP.x * 14.0)), riss = smoothstep(0.35, 0.95, riefe) * saturate(1.6 - px / 0.0014);
zange *= 1.0 - 0.32 * riss + 0.55 * (bueschel - 0.5);
limb = lerp(limb, zange, kiefer);
float3 c = lerp(body, limb, bein) * lerp(float3(0.82, 0.80, 0.78), float3(1.22, 1.16, 1.08), frac(D2 * 5.13 + 0.37)); // jedes Tier etwas heller oder dunkler
c *= 1.0 - 0.75 * fuge;
c *= 1.0 - 0.75 * grube;                                                  // in der Fühlergrube ist es dunkel
c = lerp(c, float3(0.030, 0.0185, 0.0105), lerp(VR * VR * VR * 0.12, smoothstep(0.72, 1.0, VR + 0.30 * (bueschel - 0.5)) * 0.26, leib) * (1.0 - bein)); // dünner, heller Plattenrand und Gelenke
c = lerp(c, lerp(float3(0.020, 0.0115, 0.0065), float3(0.080, 0.047, 0.022), kRand), smoothstep(lerp(0.75, 0.40, kRand), 0.95, VR) * lerp(0.30, 0.85, kRand) * fem * (1.0 - bein));
c *= lerp(0.85 + 0.3 * D2, 1.0, fem);                                     // kleine Unterschiede zwischen den Tieren
float3 callow = lerp(float3(0.30, 0.20, 0.12), float3(0.42, 0.30, 0.18), bein);
c = lerp(c, callow * lerp(0.75, 1.15, gross), smoothstep(0.0, 1.0, D0)); // frisch geschlüpft: hell graubraun, dunkelt nach
// gedehnte Gelenkhaut bei vollem Kropf: dünn, dunkelbraun und fleckig. Gleichmäßige helle Ringe sahen im PC-Lauf 5 nach Wespe aus
c = lerp(c, float3(0.0165, 0.0110, 0.0072), VR * VR * smoothstep(0.62, 1.0, D1) * saturate(0.25 + 1.1 * gross + 0.6 * (bueschel - 0.5)) * 0.8 * (1.0 - bein));
c = lerp(c, float3(0.0026, 0.0026, 0.0031), auge); // Facettenaugen: mattschwarz
c *= 1.0 - 0.7 * augRand;
c = lerp(c, float3(0.030, 0.0215, 0.0140), haar);             // Borsten und Flaum: goldbraun
// Art des Tieres (D3): 1 Königin, 2 Männchen (noch dunkler, matter), 3 fremde Ameise (leicht rötlich-grau)
float male = saturate(1.0 - abs(D3 - 2.0) * 4.0), foreign = saturate(1.0 - abs(D3 - 3.0) * 4.0);
c = lerp(c, c * float3(0.75, 0.75, 0.8), male);
c = lerp(c, c * float3(1.9, 1.35, 1.05), foreign * (1.0 - auge));
// Behaarung: seidig goldbraun; von weitem (nah = 0) der Mittelwert der Härchen. Bei streifendem Blick liegen sie dichter und schimmern
float frei = (1.0 - auge) * (1.0 - haar);
// Mittlere Entfernung (Tier rund ein Drittel so breit wie das Bild): einzelne Härchen löst man nicht mehr auf, aber ihre Büschel als seidige Strähnen
float fell = sin(breit * 1500.0 + 2.5 * sin(lang * 210.0 + gross * 9.0) + lang * 130.0) * sin(lang * 330.0 + 1.9 * sin(breit * 420.0) + D2 * 20.0);
fell *= saturate(1.7 - px / 0.0012) * (1.0 - bein);
float flaum = lerp(0.30 * dicht * (1.0 + 0.95 * fell), strich, nah) * frei * (1.0 - 0.45 * kiefer);
c = lerp(c, max(c * 1.3, lerp(lerp(0.62, 1.0, nah) * float3(0.0135, 0.0112, 0.0092) + lerp(float3(0.0175, 0.0125, 0.0077), float3(0.0720, 0.0540, 0.0350), nah) * leib + lerp(float3(0.0070, 0.0047, 0.0025), float3(0.0640, 0.0460, 0.0290), nah) * brust + lerp(float3(0.0045, 0.0031, 0.0018), float3(0.0580, 0.0415, 0.0260), nah) * kopf, lerp(float3(0.034, 0.0230, 0.0140), float3(0.016, 0.0090, 0.0060), kiefer), bein)), flaum * lerp(lerp(0.62, 0.44, nah), 0.80, Fr) * (1.0 - 0.40 * bein) * (1.0 - 0.5 * D0));
// dichter kurzer Flaum an Beinen und Fühlern: im Umriss ein weicher heller Saum statt einer harten Lackkante
float saum = bein * (1.0 - kiefer) * frei * smoothstep(0.10, 0.75, Fr) * (1.0 - 0.6 * D0);
c += float3(0.044, 0.025, 0.011) * saum;
// Staub in Nähten und Falten, fleckig
float staub = saturate(VR * 1.2) * saturate(gross * 2.4 - 0.75) * frei * (1.0 - bein) * (1.0 - 0.80 * leib);
c = lerp(c, float3(0.045, 0.034, 0.023), staub * 0.34);
// einzelne Staubkörnchen (rund 5 bis 15 µm, in Gruppen), je Tier an anderen Stellen: ganz sauber sieht keine Ameise aus, die gräbt
float3 sk = q * 330.0 + D2 * 37.0 + steig * 0.004, sc = floor(sk), sh = frac(sin(float3(dot(sc, float3(12.99, 78.23, 37.72)), dot(sc, float3(39.35, 11.14, 83.16)), dot(sc, float3(73.16, 52.24, 9.15)))) * 4375.85);
float krume = smoothstep(0.30, 0.16, length((sk - sc - 0.5 - (sh - 0.5) * 0.4) * (0.7 + 1.1 * sh.zxy)) + 0.10 * sin(dot(q, float3(2100.0, 3300.0, -1900.0))) + 0.08 * sin(dot(q, float3(-3700.0, 1500.0, 2900.0)))) * step(1.01 - 0.34 * smoothstep(0.62, 1.05, bueschel) * smoothstep(0.35, 0.75, gross) - 0.10 * VR * (1.0 - bein), frac(sh.x * 7.3 + sh.y * 3.1)) * glatt * saturate(1.6 - px / 0.0009);
c = lerp(c, float3(0.024, 0.0175, 0.0115) * (0.3 + 0.9 * sh.z), krume);
staub = max(staub, krume);
Rough = lerp(0.50 + 0.18 * gross + 0.08 * schlier, 0.30, auge);
Rough = lerp(Rough, 0.55, flaum * nah);
Rough = lerp(Rough, 0.78, 0.8 * saum);
Rough = lerp(Rough, 0.80, staub);
Rough = lerp(Rough, 0.62, haar);
Rough = lerp(Rough, 0.60, male * (1.0 - auge));
Rough = saturate(Rough + 0.06 * (1.0 - nah) * frei); // weiter weg wirkt die Behaarung als Rauheit
// Blanker Panzer zwischen den Härchen: kleine scharfe Glanzlichter statt einer Lackschicht. Coat = Anteil der blanken Fläche. Jedes
// Härchen, Staub, Naht und abgeriebene Stelle unterbricht ihn; die Unebenheit (Nor) zerteilt die Lichter weiter
// darunter spiegeln nur noch Härchen und Staub breit (Spec), sonst legt sich ein grauer Plastikschleier über das Schwarz
Spec = lerp(lerp(0.035, 0.10, bein), 0.50, saturate(flaum * lerp(0.22 - 0.08 * leib - 0.10 * brust, 0.40, bein) + staub + 0.35 * haar + male * 0.4 + 0.08 * bein + 0.5 * D0));
float blank = 0.48 - 0.16 * brust * (1.0 - fem) - 0.24 * kopf - 0.25 * leib, rauh = 0.18 + 0.05 * brust * (1.0 - fem) + 0.06 * kopf + 0.07 * leib * (1.0 - fem) - 0.01 * brust * (1.0 - fem); // enger Glanz auf Schwarz statt eines breiten goldenen Schleiers
blank = lerp(blank, 0.32 - 0.25 * kiefer - 0.25 * geissel, bein); rauh = lerp(rauh, 0.28 + 0.08 * kiefer + 0.15 * geissel, bein);
Spec *= 1.0 - 0.65 * kiefer; // sonst spiegeln die Kiefer den Himmel grau
Coat = blank * lerp(1.0, 0.55 + 0.35 * leib + 0.30 * brust, smoothstep(0.45, 0.75, gross)) * (1.0 - 0.75 * VR * (1.0 - bein));
Coat *= (1.0 - 0.85 * saum) * (1.0 - 0.45 * bein * (1.0 - kiefer) * smoothstep(0.35, 0.70, gross)); // keine langen Lackstreifen auf den Beinen
Coat *= lerp(1.0 - 0.45 * dicht * (1.0 + 0.9 * fell), 1.0 - strich, nah) * (1.0 - 0.9 * staub) * (1.0 - 0.5 * D0) * (1.0 - 0.5 * male);
// auch weiter weg nie eine glatte Schicht: Büschel der Behaarung machen das Licht fleckig
Coat *= 1.0 - (0.55 - 0.40 * leib - 0.35 * brust) * smoothstep(-0.2, 0.9, steig.y * 0.010) * saturate(1.6 - px / 0.0040);
Coat *= lerp(1.0, lerp(0.70, 1.05, kGlanz), fem);
// Kopfschild des Scan-Kopfs: vorn blanker und mit rotbraunem Rand über den Kiefern
Coat = lerp(Coat, max(Coat, 0.22 * (1.0 - strich)), scan * smoothstep(0.018, 0.026, LP.x) * smoothstep(0.016, 0.009, abs(LP.y)) * smoothstep(0.0, 0.006, LP.z));
Coat *= (1.0 - 0.35 * saturate(schlier) * (1.0 - 0.7 * leib - 0.6 * brust)) * (1.0 - grube);
Coat *= 1.0 - 0.8 * fuge;
Coat = lerp(Coat, 0.045, auge) * (1.0 - haar) * (1.0 - 0.9 * augRand);
CoatR = lerp(max(rauh + lerp(0.09, 0.16, bein) * gross + 0.08 * schlier, 0.08), 0.13, auge); // Auge: schwarz mit einem kleinen Glanzpunkt. Mit mehr Klarlack spiegelt es draußen den Himmel und wirkt grau (PC-Lauf 2)
// Glanz auf Flächen, die sich innerhalb eines Bildpunkts krümmen, verteilt sich: sonst flimmern ferne Tiere (Tokuyoshi/Kaplanyan)
float3 kr1 = ddx(NW), kr2 = ddy(NW);
float streu = min(0.5 * (dot(kr1, kr1) + dot(kr2, kr2)), 0.18);
Rough = pow(pow(Rough, 4.0) + streu, 0.25);
CoatR = pow(pow(CoatR, 4.0) + streu, 0.25);
// Röntgen-Ansicht (Erde ausgeblendet): hellgrau, Jungtiere gelblich, kaum selbstleuchtend
if (X > 0.5)
{
    c = lerp(float3(0.30, 0.30, 0.33), float3(0.22, 0.19, 0.10), smoothstep(0.0, 1.0, D0)); // gedämpft (Nutzer: zu hell)
    c = lerp(c, float3(0.08, 0.08, 0.09), VG);
    c = lerp(c, float3(0.36, 0.16, 0.12), foreign);       // Fremde im Röntgenbild rötlich
    Rough = 0.4; Coat = 0.0; Spec = 0.5;
}
Glow = c * 0.05 * X;
return c;
"""

BROOD_HLSL = r"""
// D3 = Art: 1 Ei, 2 Larve, 3 Kokon, 4 Blattlaus, 5 Beutestück, 6 Kotfleck, 7 Schimmel, 8 Marienkäfer (D0: 0 Körper, 1 Deckflügel; D1: 1 Beine)
float face = abs(dot(normalize(WP), NW)); // 1 = von vorn, 0 = Rand (WP ist von der Kamera aus gemessen)
// Ei: Milchglas. Innen trüber weißlicher Dotter, am Rand nur die klare Hülle, dort grauer und dunkler
float dotter = smoothstep(0.05, 0.85, face) * smoothstep(0.54, 0.26, length(LP * float3(1.0, 1.25, 1.25) - float3(0.05 * D2, 0.0, 0.0)) * 0.9);
float3 egg = lerp(float3(0.17, 0.155, 0.110), float3(0.38, 0.35, 0.26), saturate(dotter * 1.15));
// Larve: cremig und wässrig statt Kreide; wo sie dünn ist (Rand), sieht man in sie hinein: grauer und dunkler
float3 larva = lerp(float3(0.105, 0.085, 0.055), float3(0.200, 0.170, 0.115), smoothstep(0.08, 0.75, face));
larva = lerp(larva, float3(0.040, 0.028, 0.019), VR * (0.72 + 0.23 * D0) * smoothstep(0.25, 0.85, face)); // Darm schimmert durch, gefüttert dunkler
larva = lerp(larva, float3(0.215, 0.150, 0.080), VA);                                     // Kopfkapsel
float3 cocoon = lerp(float3(0.150, 0.098, 0.050), float3(0.215, 0.156, 0.088), D2) * lerp(0.72, 1.0, smoothstep(0.05, 0.6, face));
// die Puppe schimmert dunkler durch die dünne Hülle, kurz vor dem Schlüpfen (D1) ist sie ausgefärbt
cocoon = lerp(cocoon, cocoon * lerp(float3(0.90, 0.87, 0.80), float3(0.50, 0.44, 0.38), smoothstep(0.55, 0.95, D1)), smoothstep(0.45, 0.95, face) * smoothstep(0.46, 0.30, abs(LP.x)));
cocoon = lerp(cocoon, float3(0.05, 0.035, 0.025), VR);                                 // Kotfleck (Mekonium)
// Schwarze Bohnenlaus (Aphis fabae): mattschwarz, Schienen und Fühler gelbbraun, Augen rotbraun
float3 aphid = lerp(float3(0.0060, 0.0060, 0.0062), float3(0.0105, 0.0102, 0.0095), D2);
aphid = lerp(aphid, float3(0.120, 0.080, 0.036), VA);
aphid = lerp(aphid, float3(0.09, 0.02, 0.01), VG);
// Beutestück (Fruchtfliege): Rücken dunkler braun, Bauch blass, fast schwarze Binden; zerkaut/alt (D0) dunkler, grauer
float3 prey = lerp(float3(0.150, 0.092, 0.044), float3(0.062, 0.031, 0.013), smoothstep(-0.10, 0.12, LP.z));
prey = lerp(prey, float3(0.016, 0.010, 0.007), VR);
prey = lerp(prey, float3(0.090, 0.050, 0.022), VA);
// Facettenauge: dunkles Ziegelrot aus vielen kleinen Linsen; wohin man genau hineinsieht, ist es fast schwarz
{
    float2 w = float2(LP.z, LP.x + LP.z * 0.12) * 118.0;
    float reihe = floor(w.y / 0.866 + 0.5);
    float2 z = float2(frac(w.x + frac(reihe * 0.5)) - 0.5, w.y - reihe * 0.866);
    float weit = abs(ddx(w.x)) + abs(ddy(w.x)) + abs(ddx(w.y)) + abs(ddy(w.y));
    float linse = lerp(1.0 - smoothstep(0.30, 0.52, length(z)), 0.62, saturate(weit * 0.9));
    float3 auge = lerp(float3(0.014, 0.0025, 0.002), float3(0.050, 0.0075, 0.005), linse);
    auge *= lerp(1.0, 0.22, smoothstep(0.86, 0.99, face));
    prey = lerp(prey, auge, VG);
}
prey = lerp(prey, float3(0.030, 0.018, 0.010), VB);           // Borsten
// Art (D1): 0 Fliege, 0,5 Mehlwurm (bernsteinfarben, glatt), 1 Grille (sandbraun, dunkel gezeichnet)
float3 worm = lerp(lerp(float3(0.30, 0.125, 0.030), float3(0.075, 0.026, 0.009), VR), float3(0.28, 0.125, 0.036), VA);
prey = D1 > 0.25 ? worm : prey; // die Grille (D1 1) bekommt ihre Zeichnung weiter unten
prey *= 0.88 + 0.24 * D2;
prey = lerp(prey, float3(0.07, 0.055, 0.04) + prey * 0.2, D0); // zerkaut/alt: graubraun
// Kotfleck (Toilettenecke): dunkelbraun, frisch feucht glänzend, alt (D1) trocken und matt
float3 feces = lerp(float3(0.018, 0.012, 0.008), float3(0.035, 0.026, 0.018), D1);
feces = lerp(feces, feces * 0.7, VR);
// Schimmel: weißgrauer Rasen, mit dem Alter (D1) grünlich, Sporenköpfchen (VB) dunkel
float3 mold = lerp(float3(0.62, 0.62, 0.58), float3(0.30, 0.36, 0.22), D1);
mold = lerp(mold, lerp(float3(0.25, 0.25, 0.22), float3(0.05, 0.07, 0.04), D1), VB);
float3 col = D3 < 1.5 ? egg : (D3 < 2.5 ? larva : (D3 < 3.5 ? cocoon : (D3 < 4.5 ? aphid : (D3 < 5.5 ? prey : (D3 < 6.5 ? feces : mold)))));
bool kaefer = D3 > 7.5;
float punkt = 0.0;
if (kaefer)
{
    // Siebenpunkt: schwarz mit elfenbeinweißen Ecken; Deckflügel orangerot mit sieben Punkten, der vorderste liegt auf der Naht
    float3 e = float3(LP.x, abs(LP.y), LP.z);
    float rand = min(min((length(e - float3(0.225, 0.0, 0.245)) - 0.066), (length((e - float3(0.09, 0.235, 0.259)) * float3(1.0, 0.85, 0.85)) - 0.050)),
                     min((length((e - float3(-0.09, 0.135, 0.363)) * float3(1.0, 0.9, 0.9)) - 0.066), (length((e - float3(-0.27, 0.215, 0.291)) * float3(1.0, 0.85, 0.85)) - 0.060)));
    punkt = 1.0 - smoothstep(-0.005, 0.005, rand);
    float weiss = 1.0 - smoothstep(0.030, 0.042, length((e - float3(0.278, 0.075, 0.215)) * float3(1.0, 0.75, 0.6)));
    float3 rot = float3(0.43, 0.034, 0.006);
    float3 deck = lerp(lerp(rot, float3(0.60, 0.42, 0.24), weiss), float3(0.0085, 0.0075, 0.007), punkt);
    deck = lerp(deck, float3(0.16, 0.050, 0.020), VB);       // Unterseite
    float3 koerper = lerp(float3(0.0085, 0.0078, 0.0075), float3(0.60, 0.52, 0.37), smoothstep(0.42, 0.58, VR));
    koerper = lerp(koerper, lerp(float3(0.060, 0.032, 0.014), float3(0.011, 0.009, 0.008), D1), VA); // Fühler und Taster braun, Beine (D1) schwarz
    col = D0 > 0.5 ? deck : koerper;
}
// Feine Zeichnung (sonst glatt wie Plastik): Insekten, Fettkörper der Larve, gesponnene Seide des Kokons
bool grille = D3 > 4.5 && D3 < 5.5 && D1 > 0.75;
float3 q = LP;
float dichte = D3 < 1.5 ? 6.0 : (D3 < 2.5 ? 13.0 : (D3 < 3.5 ? 11.0 : (kaefer ? 42.0 : (grille ? 30.0 : 13.0))));
float3 r = q * dichte + D2 * 17.0;
RAUSCHEN
float grainy = (gross * 2.0 - 1.0) * (D3 > 5.5 && !kaefer ? 0.0 : 1.0);
float3 hang = steig * (D3 < 1.5 ? 0.0 : (D3 < 2.5 ? 0.0012 : (D3 < 3.5 ? 0.0012 : (D3 < 5.5 ? (grille ? 0.0011 : 0.0014) * (1.0 - 0.9 * VA) : (kaefer ? 0.00022 : 0.0))))) * (1.0 - VG);
RELIEF
if (D3 < 1.5) col *= 1.0 + 0.22 * grainy * dotter;
else if (D3 < 2.5)
{
    // Larve: unter der dünnen Haut weiße Körnchen im Fettkörper, dazwischen grauer und durchsichtiger
    col = lerp(col, col * float3(0.84, 0.82, 0.75), smoothstep(0.55, 0.25, gross) * (1.0 - VA));
    col = lerp(col, float3(0.245, 0.212, 0.148), smoothstep(0.45, 0.85, gross) * 0.55 * (1.0 - VA) * (1.0 - 0.95 * VR));
}
else if (D3 > 5.5 && D3 < 6.5)
{
    // Kotfleck: am Rand in die Erde gezogen, körnig. Als glatte Plättchen lagen sie grau auf dem Boden (PC-Runde 26)
    col = lerp(float3(0.036, 0.027, 0.020) * (0.55 + 0.8 * gross), col, smoothstep(0.42, 0.80, VR + 0.45 * (gross - 0.5)));
}
else if (D3 < 3.5)
{
    // Kokon: Gespinst aus kreuz und quer gelegten Seidenfäden, darunter die dichter gewebte Lage. Aus der Ferne verschwimmt es
    float faden = 0.0;
    for (int s = 0; s < 6; s++)
    {
        float w = float(s) * 0.52 + 0.3 + D2;
        float3 lauf = float3(cos(w), sin(w) * 0.80, sin(w * 1.7 + 1.0) * 0.60) * (62.0 + 11.0 * float(s));
        float p = dot(q, lauf) + 1.7 * gross + float(s) * 0.37;
        float breit = abs(ddx(p)) + abs(ddy(p));
        float ab = abs(frac(p) - 0.5);
        faden = max(faden, (1.0 - smoothstep(0.02, 0.085 + breit, ab)) * smoothstep(0.9, 0.25, breit) * frac(sin(floor(p) * 12.99 + float(s) * 7.0) * 437.58));
    }
    col *= (0.88 + 0.24 * grainy) * (1.0 - VR * 0.5);     // Seide ist fleckig wie Pergament, nicht glatt wie eine Bohne
    col = lerp(col, col * 1.22 + 0.010, faden * (1.0 - VR));
}
if (grille)
{
    // Zeichnung der Grille: Die Ränder der Flecken zerfallen in feine Sprenkel, dazu Poren. Die Ecken-Farbe allein war dafür zu grob
    float dunkel = smoothstep(0.05, 1.15, VR * 0.95 + 0.80 * (gross - 0.42) * (1.0 - VB));
    float3 hell = float3(0.200, 0.110, 0.045) * (0.45 + 1.1 * gross);
    float3 haut = lerp(lerp(hell, float3(0.082, 0.040, 0.017), smoothstep(0.05, 0.55, dunkel)), float3(0.020, 0.011, 0.007), smoothstep(0.40, 0.95, dunkel));
    haut = lerp(haut, float3(0.105, 0.058, 0.025), VB);
    haut = lerp(haut, float3(0.010, 0.008, 0.006), VG) * (0.88 + 0.24 * D2);
    col = lerp(haut, float3(0.07, 0.055, 0.04) + haut * 0.2, D0);
}
if (D3 > 3.5 && D3 < 5.5 && !grille)
{
    float much = D3 < 4.5 ? 0.30 : (D1 > 0.25 && D1 < 0.75 ? 0.10 : 0.22);
    col *= 1.0 + much * grainy * (1.0 - VG) * (1.0 - 0.8 * VA); // an den Gliedern wäre das Muster in die Länge gezogen wie Baumrinde
}
Rough = D3 < 1.5 ? 0.16 : (D3 < 2.5 ? 0.34 : (D3 < 3.5 ? 0.70 : (D3 < 4.5 ? 0.62 : (D3 < 5.5 ? (D1 > 0.25 && D1 < 0.75 ? 0.24 : lerp(0.50, 0.36, VG)) : (D3 < 6.5 ? 0.97 : 0.95)))));
if (kaefer)
{
    col *= 1.0 + 0.16 * grainy * (1.0 - punkt);
    Rough = lerp(D0 > 0.5 ? 0.20 : 0.30, 0.55, saturate(VB * D0 + VA));
}
Rough = saturate(Rough + (D3 > 1.5 && D3 < 2.5 ? 0.06 + 0.26 * grainy : 0.12 * grainy)); // Larve: matte und feuchte Stellen statt gleichmäßig Wachs
// Glanz auf Flächen, die sich innerhalb eines Bildpunkts krümmen, verteilt sich: sonst flimmern ferne Tiere (Tokuyoshi/Kaplanyan)
float3 kr1 = ddx(NW), kr2 = ddy(NW);
Rough = pow(pow(Rough, 4.0) + min(0.5 * (dot(kr1, kr1) + dot(kr2, kr2)), 0.18), 0.25);
// Sss geht an Opacity: 1 = deckend, kleiner = MEHR Licht scheint durch. Sub = Farbe dieses Lichts.
// Insekten und Kot sind deckend; nur Beine und Mehlwurm lassen etwas Licht in der eigenen Farbe durch.
// Sub kommt zur Grundfarbe dazu: Mit doppelt so viel war die Brut im Nest cremeweiß überstrahlt (PC-Runden 24 bis 26)
bool dense = (D3 > 3.5 && D3 < 6.5) || kaefer;
Sss = D3 < 1.5 ? 0.45 : D3 < 2.5 ? lerp(0.45, 0.78, face) : (D3 < 3.5 ? 0.35 : (dense ? 1.0 : 0.4));
Sub = dense ? col * (D3 > 4.5 && D3 < 5.5 ? (D1 > 0.25 && D1 < 0.75 ? 0.30 : 0.15) : 0.05) * (1.0 - VG) : (D3 < 1.5 ? float3(0.36, 0.31, 0.22) : (D3 < 2.5 ? float3(0.090, 0.052, 0.026) * (1.0 - 0.8 * VR * smoothstep(0.25, 0.85, face)) : float3(0.085, 0.048, 0.022)));
// Röntgen-Ansicht: Brut rosa, Läuse grün, Beute orange, Kot und Schimmel kaum sichtbar dunkel
if (X > 0.5)
{
    col = D3 < 3.5 ? float3(0.45, 0.06, 0.14) : (D3 < 4.5 ? float3(0.10, 0.30, 0.08) : (D3 < 5.5 ? float3(0.40, 0.18, 0.04) : float3(0.08, 0.08, 0.07)));
    Rough = 0.4; Sss = 0.1;
}
if (X > 0.5 && kaefer) col = float3(0.45, 0.10, 0.04);
Glow = col * 0.05 * X;
return col;
"""


# Ganze Ameisen (ab 14 cm): Beine und Fühler sind dort schmaler als ein Bildpunkt und verschwanden, der Leib blieb als Perle übrig.
# Sie werden nie schmaler als 1,5 Bildpunkte gezeichnet. Bildpunkt = Größe eines Bildpunkts je cm Abstand, setzt UAntCreaturesComponent (0 = aus).
FERN_BEINE_HLSL = r"""
float dick = 0.75 * Bildpunkt * length(WP) - 0.008; // 0,008 cm = halbe Dicke der Glieder in dieser Form (MK_WholeAnt)
return NW * step(0.75, VA) * clamp(dick, 0.0, 0.010);
"""

# Glanzpunkte sind von fern kleiner als ein Bildpunkt: Sie verteilen sich, sonst blinken die Leiber wie Perlen
FERN_GLANZ_HLSL = r"""
float fern = smoothstep(0.0020, 0.0085, px);
Coat *= 1.0 - 0.65 * fern;
Rough = lerp(Rough, max(Rough, 0.66), 0.7 * fern);
"""


def _code(text):
    return text.replace("\nRAUSCHEN\n", "\n" + RAUSCHEN).replace("\nRELIEF\n", "\n" + RELIEF)


def _lage_im_raum(h, m, cu):
    """Lage im Raum von der Kamera aus (WP) und glatte Normale (NW) an den Knoten."""
    # von der Kamera aus gemessen, sonst fehlen weit weg vom Ursprung Nachkommastellen
    wp = h["expr"](m, unreal.MaterialExpressionWorldPosition, -800, 690)
    try:
        wp.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    except Exception as e:  # noqa: BLE001
        h["warn"]("Ameisen-Material: Lage nicht von der Kamera aus: %s" % e)
    for node, pin in ((wp, "WP"), (h["expr"](m, unreal.MaterialExpressionVertexNormalWS, -800, 800), "NW")):
        if not MEL.connect_material_expressions(node, "", cu, pin):
            h["warn"]("Ameisen-Material: %s nicht verbunden" % pin)


def _relief_inputs(h, m, cu):
    """Lage in der Form (LP) und im Raum (WP), glatte Normale (NW) an den Knoten; die Normale des Materials kommt fertig aus Nor."""
    _lage_im_raum(h, m, cu)
    if not MEL.connect_material_expressions(h["expr"](m, unreal.MaterialExpressionLocalPosition, -800, 580), "", cu, "LP"):
        h["warn"]("Ameisen-Material: LP nicht verbunden")
    h["setp"](m, "tangent_space_normal", False)  # die Normale kommt fertig im Raum aus der Rechnung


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
        # glatte Normale: die Normale des Materials kommt aus demselben Knoten, das wäre ein Kreis
        if not MEL.connect_material_expressions(h["expr"](m, unreal.MaterialExpressionVertexNormalWS, x0 - 250, 350), "", fr, "Normal"):
            h["warn"]("Ameisen-Material: Fresnel ohne glatte Normale")
        MEL.connect_material_expressions(fr, "", cu, "Fr")


def _xray(h, m, cu):
    """Parameter "Roentgen" (0/1, setzt UAntCreaturesComponent) an X, Ausgang Glow an Emissive."""
    x = h["scalar_param"](m, "Roentgen", 0.0, -800, 470)
    if not MEL.connect_material_expressions(x, "", cu, "X"):
        h["warn"]("Ameisen-Material: Roentgen-Parameter nicht verbunden")
    MEL.connect_material_property(cu, "Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def far_material(h):
    """Ganze Ameisen ab 14 cm: derselbe Panzer, Beine und Fühler mindestens 1,5 Bildpunkte breit, ruhigerer Glanz."""
    return cuticle_material(h, "M_AmeiseFern")


def _fern_beine(h, m):
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 900)
    cu.set_editor_property("code", FERN_BEINE_HLSL)
    cu.set_editor_property("description", "Beine nie schmaler als 1,5 Bildpunkte")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VA", "Bildpunkt", "WP", "NW"]])
    _lage_im_raum(h, m, cu)
    vc = h["expr"](m, unreal.MaterialExpressionVertexColor, -800, 900)
    if not MEL.connect_material_expressions(vc, "A", cu, "VA"):
        h["warn"]("M_AmeiseFern: Ecken-Farbe A nicht verbunden")
    if not MEL.connect_material_expressions(h["scalar_param"](m, "Bildpunkt", 0.0, -800, 1000), "", cu, "Bildpunkt"):
        h["warn"]("M_AmeiseFern: Bildpunkt nicht verbunden")
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)


def _im_nest(h, m):
    """Unter der Erde gibt es keinen Himmel, der sich spiegeln könnte: dort lagen große hellgraue, scharf begrenzte Flecken auf den
    Rücken und weiße Säume an den Beinen (PC-Lauf 4, 110). ImNest = 1, sobald die Kamera im Nest ist (UAntCreaturesComponent)."""
    ao = h["expr"](m, unreal.MaterialExpressionLinearInterpolate, -350, 1300)
    ao.set_editor_property("const_a", 1.0)
    ao.set_editor_property("const_b", 0.35)
    if not MEL.connect_material_expressions(h["scalar_param"](m, "ImNest", 0.0, -800, 1300), "", ao, "Alpha"):
        h["warn"]("Ameisen-Material: ImNest nicht verbunden")
    MEL.connect_material_property(ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)


def cuticle_material(h, name="M_AmeisePanzer"):
    fern = name != "M_AmeisePanzer"
    m = h["new_material"](name)
    h["setp"](m, "used_with_instanced_static_meshes", True)
    if ZWEITER_GLANZ:
        h["setp"](m, "shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 0)
    einfach = "" if ZWEITER_GLANZ else "Rough = lerp(Rough, CoatR, 0.8 * Coat); Spec = lerp(Spec, 0.5, Coat);\n"
    cu.set_editor_property("code", _code(CUTICLE_HLSL.replace("Glow = c *", (FERN_GLANZ_HLSL if fern else "") + einfach + "Glow = c *")))
    cu.set_editor_property("description", "Ameisen-Panzer (Lasius niger)")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "Fr", "X", "LP", "WP", "NW"]])
    cu.set_editor_property("additional_outputs", [_custom_output("Rough", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                                                  _custom_output("Coat", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                                                  _custom_output("Spec", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                                                  _custom_output("CoatR", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                                                  _custom_output("Nor", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _relief_inputs(h, m, cu)
    _inputs(h, m, cu, -800, True)
    _xray(h, m, cu)
    # Ausgänge erst jetzt: vorher übersetzt Unreal halb verbundene Zwischenstände ("missing input" im Log)
    MEL.connect_material_property(cu, "Nor", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    # zweite Glanzschicht: Anteil und Rauheit des blanken Panzers (Namen der Eingänge bei Clear Coat: Custom Data 0 und 1)
    for name, nr in (("Coat", 0), ("CoatR", 1)) if ZWEITER_GLANZ else ():
        ziel = getattr(unreal.MaterialProperty, "MP_CUSTOM_DATA_%d" % nr, None) or getattr(unreal.MaterialProperty, "MP_CUSTOM_DATA%d" % nr, None)
        if ziel is None or not MEL.connect_material_property(cu, name, ziel):
            h["warn"]("Ameisen-Material: %s (Clear Coat) nicht verbunden" % name)
    MEL.connect_material_property(cu, "Spec", unreal.MaterialProperty.MP_SPECULAR)
    _im_nest(h, m)
    if fern:
        _fern_beine(h, m)
    return h["finish"](m)


def brood_material(h):
    m = h["new_material"]("M_AmeiseBrut")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    h["setp"](m, "shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 0)
    cu.set_editor_property("code", _code(BROOD_HLSL))
    cu.set_editor_property("description", "Brut: Ei, Larve, Kokon")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "X", "LP", "WP", "NW"]])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    cu.set_editor_property("additional_outputs", [_custom_output("Rough", F1), _custom_output("Sss", F1),
                                                  _custom_output("Nor", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                                                  _custom_output("Sub", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _relief_inputs(h, m, cu)
    _inputs(h, m, cu, -800, False)
    _xray(h, m, cu)
    # Ausgänge erst jetzt: vorher übersetzt Unreal halb verbundene Zwischenstände ("missing input" im Log)
    MEL.connect_material_property(cu, "Nor", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Sss", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(h["const1"](m, 0.35, -350, 250), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(cu, "Sub", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    _im_nest(h, m)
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
// Von weitem sind die Adern schmaler als ein Bildpunkt und zerfielen in lose Striche: dort gehen sie in eine etwas dichtere Haut über
float fern = smoothstep(0.6, 2.2, fwidth(U.x) * VR), klein = smoothstep(0.02, 0.10, fwidth(U.y));
float ader = VR * (1.0 - fern);
float3 c = lerp(float3(0.17, 0.145, 0.112), float3(0.085, 0.046, 0.019), ader);
// Zartes Schillern: Licht aus Ober- und Unterseite der Haut (rund 0,3 bis 0,6 µm dick) überlagert sich je nach Blickwinkel
float quer = dot(normalize(WP), normalize(NW)), innen = sqrt(1.0 - (1.0 - quer * quer) / 2.43);
float dick = 0.32 + 0.20 * U.y + 0.06 * sin(U.x * 9.0 + U.y * 14.0);
float3 farbe = 0.5 - 0.5 * cos(6.2832 * 3.12 * dick * innen / float3(0.61, 0.55, 0.465));
c *= lerp(float3(1.0, 1.0, 1.0), 0.62 + 0.76 * farbe, 0.55 * (1.0 - ader) * (1.0 - klein) * (1.0 - 0.6 * abs(quer)));
Opac = lerp(lerp(0.19, 0.27, klein), 0.48, ader) * (1.0 - D1);
Rau = 0.4;
Spec = 0.25;
// D0 > 0: eine von vielen dünnen Lagen eines schlagenden Flügels (Schleier), D0 = Deckkraft. Weiche Ränder, keine Adern, kein Glanz
if (D0 > 0.0) {
    float weich = smoothstep(0.0, 0.25, U.x) * (1.0 - smoothstep(0.65, 1.0, U.x)) * smoothstep(0.0, 0.12, U.y) * (1.0 - smoothstep(0.78, 1.0, U.y));
    c = float3(0.075, 0.069, 0.061); Opac = min(1.0, D0 * 1.35) * weich * (1.0 - VR); Rau = 0.9; Spec = 0.0;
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
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "X", "U", "WP", "NW"]])
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    cu.set_editor_property("additional_outputs", [_custom_output("Opac", F1), _custom_output("Rau", F1), _custom_output("Spec", F1),
                                                  _custom_output("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _inputs(h, m, cu, -800, False)
    if not MEL.connect_material_expressions(h["expr"](m, unreal.MaterialExpressionTextureCoordinate, -800, 600), "", cu, "U"):
        h["warn"]("Flügel: UV nicht verbunden")
    _lage_im_raum(h, m, cu)
    _xray(h, m, cu)
    # Ausgänge erst jetzt: vorher übersetzt Unreal halb verbundene Zwischenstände ("missing input" im Log)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Opac", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(cu, "Rau", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(cu, "Spec", unreal.MaterialProperty.MP_SPECULAR)
    return h["finish"](m)


def crumb_material(h):
    m = h["new_material"]("M_AmeiseKruemel")
    h["setp"](m, "used_with_instanced_static_meshes", True)
    cu = h["expr"](m, unreal.MaterialExpressionCustom, -350, 0)
    cu.set_editor_property("code", _code(KRUEMEL_HLSL))
    cu.set_editor_property("description", "Getragener Erdkrümel")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property("inputs", [_custom_input(n) for n in ["VR", "VG", "VB", "VA", "D0", "D1", "D2", "D3", "LP", "WP", "NW"]])
    cu.set_editor_property("additional_outputs", [_custom_output("Rough", unreal.CustomMaterialOutputType.CMOT_FLOAT1),
                                                  _custom_output("Nor", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    _relief_inputs(h, m, cu)
    _inputs(h, m, cu, -800, False)
    MEL.connect_material_property(cu, "Nor", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(cu, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(h["const1"](m, 0.4, -350, 250), "", unreal.MaterialProperty.MP_SPECULAR)
    return h["finish"](m)


def build(h):
    for f in (cuticle_material, far_material, brood_material, crumb_material, honey_material, wing_material):
        try:
            f(h)
        except Exception as e:  # noqa: BLE001  (ein fehlendes Material soll die anderen nicht verhindern)
            h["warn"]("%s fehlgeschlagen: %s" % (f.__name__, e))
    h["log"]("Ameisen-Materialien: M_AmeisePanzer, M_AmeiseFern, M_AmeiseBrut, M_AmeiseKruemel, M_AmeiseHonig, M_AmeiseFluegel")
