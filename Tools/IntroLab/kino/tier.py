# -*- coding: utf-8 -*-
"""Film-Ameisen in Blender: Material, Haare, Flügel und das Zusammensetzen einer Ameise aus den Gelenken des Films."""
import math

import bpy
import numpy as np
from mathutils import Matrix, Vector

import ameise as A
import nah  # noqa: F401  ersetzt Kopf, Kiefer, Beine und Fühler in ameise.TEILE durch die Teile nach Makrofotos


class Mat:
    def __init__(s, name):
        s.m = bpy.data.materials.new(name)
        s.m.use_nodes = True
        s.t = s.m.node_tree
        s.b = next(n for n in s.t.nodes if n.type == "BSDF_PRINCIPLED")
        s.out = next(n for n in s.t.nodes if n.type == "OUTPUT_MATERIAL")

    def n(s, typ, **kw):
        x = s.t.nodes.new(typ)
        for k, v in kw.items():
            setattr(x, k, v)
        return x

    def l(s, a, b):
        s.t.links.new(a, b)

    def math(s, op, a, b=None, c=None, clamp=False):
        x = s.n("ShaderNodeMath", operation=op, use_clamp=clamp)
        for i, v in enumerate((a, b, c)):
            if v is None:
                continue
            if hasattr(v, "links") or hasattr(v, "is_linked"):
                s.l(v, x.inputs[i])
            else:
                x.inputs[i].default_value = v
        return x.outputs[0]

    def mix(s, f, a, b, blend="MIX"):
        x = s.n("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        for i, v in ((0, f), (6, a), (7, b)):
            if hasattr(v, "is_linked"):
                s.l(v, x.inputs[i])
            else:
                x.inputs[i].default_value = v if i == 0 else (*v, 1)[:4]
        return x.outputs[2]

    def noise(s, co, scale, detail=3.0, rough=.55):
        x = s.n("ShaderNodeTexNoise")
        s.l(co, x.inputs["Vector"])
        x.inputs["Scale"].default_value, x.inputs["Detail"].default_value, x.inputs["Roughness"].default_value = scale, detail, rough
        return x.outputs["Fac"] if "Fac" in x.outputs else x.outputs[0]

    def ramp(s, f, stops):
        x = s.n("ShaderNodeValToRGB")
        s.l(f, x.inputs[0])
        e = x.color_ramp.elements
        while len(e) < len(stops):
            e.new(.5)
        for q, (p, c) in zip(e, stops):
            q.position, q.color = p, (*c, 1) if len(c) == 3 else c
        return x.outputs[0]


def panzer(name="panzer", dunkel=(.0135, .0068, .0036), hell=(.044, .0245, .0125), rand=(.088, .056, .029), skala=1.0):
    """Chitin: fast schwarz mit braunem Schimmer, feine Netzstruktur, wachsiger Glanz; Beine und Plattenränder rotbraun durchscheinend"""
    m = Mat(name)
    c = m.n("ShaderNodeSeparateColor")
    at = m.n("ShaderNodeAttribute", attribute_name="Maske")
    m.l(at.outputs["Color"], c.inputs[0])
    R, G, B, BEIN = c.outputs[0], c.outputs[1], c.outputs[2], at.outputs["Alpha"]
    tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    gross = m.noise(tc, 55 * skala, 4)
    f1 = m.mix(gross, tuple(x * .7 for x in dunkel), tuple(x * 1.7 for x in (dunkel[0], dunkel[1] * .95, dunkel[2] * .9)))
    f2 = m.mix(gross, tuple(x * .62 for x in hell), hell)
    col = m.mix(BEIN, f1, f2)
    col = m.mix(m.math("MULTIPLY", R, .85), col, rand)
    auge = m.mix(m.noise(tc, 300 * skala, 1), (.0035, .0028, .0025), (.010, .0075, .006))
    col = m.mix(G, col, auge)
    col = m.mix(B, col, (.09, .045, .02))
    # echte Tiere sind nie einfarbig: rötliche Stellen, wo der Panzer dünn ist, Staub und Erdkrümelchen in den Mulden
    duenn = m.math("MULTIPLY", m.math("SUBTRACT", m.noise(tc, 21 * skala, 3), .46), 2.2, clamp=True)
    col = m.mix(m.math("MULTIPLY", duenn, .35), col, (.046, .0175, .0070))
    staub = m.math("MULTIPLY", m.math("SUBTRACT", m.noise(tc, 95 * skala, 6, .72), .585), 7, clamp=True)
    staub = m.math("MULTIPLY", staub, m.math("SUBTRACT", 1, G))
    col = m.mix(m.math("MULTIPLY", staub, .22), col, (.15, .105, .065))
    m.l(col, m.b.inputs["Base Color"])
    ra = m.math("ADD", .27, m.math("MULTIPLY", m.noise(tc, 160 * skala, 6, .75), .30))
    ra = m.math("ADD", ra, m.math("MULTIPLY", staub, .35))
    ra = m.math("SUBTRACT", ra, m.math("MULTIPLY", m.math("ADD", G, B), .22))
    m.l(ra, m.b.inputs["Roughness"])
    m.b.inputs["IOR"].default_value = 1.50
    m.b.inputs["Specular IOR Level"].default_value = .30       # viel mehr, und der Panzer sieht aus wie gebürstetes Metall
    m.b.inputs["Coat Weight"].default_value = .06
    m.b.inputs["Coat Roughness"].default_value = .22
    ss = m.math("ADD", m.math("MULTIPLY", BEIN, .10), m.math("MULTIPLY", R, .4), clamp=True)
    m.l(ss, m.b.inputs["Subsurface Weight"])
    m.b.inputs["Subsurface Radius"].default_value = (1, .55, .30)
    m.b.inputs["Subsurface Scale"].default_value = .016
    # Netzstruktur (Mikroskulptur) quer zum Körper + feine Runzeln
    mp = m.n("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1, 1, 2.3)
    m.l(tc, mp.inputs[0])
    vo = m.n("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE")
    m.l(mp.outputs[0], vo.inputs["Vector"])
    vo.inputs["Scale"].default_value = 420 * skala
    netz = m.math("MINIMUM", m.math("MULTIPLY", vo.outputs[0], 5), 1)
    va = m.n("ShaderNodeTexVoronoi", feature="F1")            # Facetten der Augen
    m.l(tc, va.inputs["Vector"])
    va.inputs["Scale"].default_value = 900 * skala
    fac = m.math("SUBTRACT", 1, m.math("POWER", va.outputs["Distance"], 2.0))
    h = m.n("ShaderNodeMix", data_type="FLOAT")
    m.l(G, h.inputs[0]); m.l(m.math("ADD", m.math("MULTIPLY", netz, .5), m.math("MULTIPLY", m.noise(tc, 130 * skala, 6, .7), 1.6)), h.inputs[2]); m.l(m.math("MULTIPLY", fac, 1.6), h.inputs[3])
    bu = m.n("ShaderNodeBump")
    bu.inputs["Strength"].default_value = .42
    bu.inputs["Distance"].default_value = .0014
    m.l(h.outputs[0], bu.inputs["Height"])
    m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


FILM, SCHLIEREN = False, .55                           # Werte für den Film (Ameise klein im Bild) statt für die Steam-Nahaufnahme; Stärke der Glanzstreifen auf dem Panzer
RAND = (.42, (.060, .030, .014))                      # helle Hinterränder der Hinterleibsringe: Deckung, Farbe (der Film setzt sie kräftiger, dort ist sie klein im Bild)


def chitin(name="chitin", glied=False, skala=1.0, echt=False, leib=False):
    """Panzer nach Makrofotos von Lasius niger (gleiche Farben wie bei den Steam-Bildern): schwarzbraun, blank mit kleinen harten Glanzlichtern, feines Netz;
    Beine und Fühler in der Mitte schwarzbraun, an Gelenken und Füßen gelbbraun (Alpha = Helligkeit am Glied aus nah.py)"""
    m = Mat(name); at = m.n("ShaderNodeAttribute", attribute_name="Maske"); c = m.n("ShaderNodeSeparateColor"); m.l(at.outputs["Color"], c.inputs[0])
    R, G, B, BEIN = c.outputs[0], c.outputs[1], c.outputs[2], at.outputs["Alpha"]; tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    gross, fein = m.noise(tc, 34 * skala, 5, .6), m.noise(tc, 420 * skala, 4, .7)
    k = m.ramp(gross, [(.30, (.0022, .0015, .0013)), (.55, (.0036, .0022, .0017)), (.78, (.0080, .0040, .0026))] if FILM else [(.30, (.0042, .0026, .0020)), (.55, (.0068, .0038, .0027)), (.78, (.0130, .0064, .0039))])
    if not glied:                                    # am Rumpf heißt Alpha nur "Hüfte, Taster": nicht so hell wie ein Gelenk
        BEIN = m.math("MULTIPLY", BEIN, .10 if leib else .55)
    b = m.ramp(BEIN, [(.20, (.0045, .0028, .0020)), (.45, (.0070, .0040, .0026) if FILM else (.0095, .0052, .0031)), (.75, (.0170, .0085, .0040) if FILM else (.0240, .0115, .0050)), (1.0, (.0380, .0180, .0074))])
    if echt:                                         # Teile aus dem Scan: Glieder bernsteinbraun wie auf dem Mikroskopfoto, der Rumpf dunkel rotbraun
        k = m.ramp(gross, [(.30, (.0034, .0021, .0017)), (.55, (.0056, .0032, .0024)), (.78, (.0105, .0054, .0035))])
        b = m.ramp(BEIN, [(.20, (.0130, .0066, .0034)), (.45, (.0230, .0118, .0060)), (.75, (.0380, .0195, .0095)), (1.0, (.0560, .0300, .0145))])
    b = m.mix(m.math("MULTIPLY", fein, .25 if FILM else .55), b, (.010, .006, .004))
    col = m.mix(m.math("MULTIPLY", BEIN, 8, clamp=True), k, b)
    if leib:                                         # Hinterränder der Ringe: schmal, matt und nur wenig heller
        col = m.mix(m.math("MULTIPLY", R, .22), col, (.015, .0082, .0050)); B = 0
    elif echt and not glied:                         # zum Mund hin rotbraun mit dunkleren Flecken
        col = m.mix(R, col, m.ramp(m.noise(tc, 110, 4, .6), [(.30, (.0230, .0085, .0040)), (.70, (.0480, .0190, .0088))]))
    col = m.mix(m.math("MULTIPLY", R, 0 if echt else RAND[0]), col, RAND[1]); col = m.mix(G, col, m.mix(R, (.0022, .0018, .0016) if FILM else (.0013, .0011, .0010), (.0120, .0088, .0070) if FILM else (.0190, .0145, .0118)) if echt and not glied and not leib else AUGENFARBE); col = m.mix(B, col, (.0040, .0024, .0018) if echt else (.0095, .0058, .0040) if FILM else (.07, .036, .016))
    if echt and not glied:                           # Alpha 1 am Rumpf: anhaftende Erdkrümel
        staub = m.math("GREATER_THAN", at.outputs["Alpha"], .95); col = m.mix(staub, col, m.ramp(fein, [(.3, (.060, .040, .025)), (.7, (.190, .140, .090))]))
    if FILM and DUNKEL < 1:                          # in voller Sonne wirkt sonst auch fast schwarzes Chitin wie milchiges braunes Plastik
        col = m.mix(DUNKEL, (0, 0, 0), col)
    m.l(col, m.b.inputs["Base Color"])
    # fleckig wechselnde Rauheit statt einer Lackschicht: der Glanz bricht körnig auf, dazwischen bleibt es tief schwarzbraun
    ra = m.math("ADD", (.09 if glied or FILM else .105) + RAUH + (.09 if glied and echt and FILM else 0), m.math("MULTIPLY", m.noise(tc, 90 * skala, 6, .75), .17)); ra = m.math("ADD", ra, m.math("MULTIPLY", m.math("MULTIPLY", BEIN, 6, clamp=True), m.math("MULTIPLY", m.noise(tc, 210 * skala, 4, .7), (.05 if FILM else .16 if echt else .34) if glied else .08)))
    if echt:                                         # das Relief kommt vom Tier selbst; blank würde es zu Kratzern aus Licht
        ra = m.math("ADD", ra, m.math("ADD", .05 if glied else .045, m.math("MULTIPLY", R, .16)))
    # Schlieren wie auf echtem Panzer: langgezogene, leicht verwirbelte Streifen, mal blanker, mal matter
    if not glied and SCHLIEREN:
        ms = m.n("ShaderNodeMapping"); ms.inputs["Scale"].default_value = (1, 1, .16); ms.inputs["Rotation"].default_value = (.15, .22, 0); m.l(tc, ms.inputs[0])
        ra = m.math("ADD", ra, m.math("MULTIPLY", m.math("SUBTRACT", m.noise(ms.outputs[0], 330 * skala, 5, .62), .5), SCHLIEREN * (.45 if echt else 1)))
    ra = m.math("MAXIMUM", m.math("SUBTRACT", ra, m.math("MULTIPLY", B, -.42 if echt else .16)), .05)
    ar, asp = (AUGRAU, AUGSPEC) if FILM else (.24, .42) if echt else (.40, .10)          # mattes, dunkles Auge auf blankem Kopf
    if echt and not glied:
        ra = m.math("ADD", ra, m.math("MULTIPLY", staub, .5))
    m.l(m.mix(G, ra, (ar, ar, ar)), m.b.inputs["Roughness"])       # Facettenauge: viele winzige Linsen streuen das Licht, von weitem mattschwarz statt Glaskugel
    asp = m.mix(R, (.10, .10, .10), (.50, .50, .50)) if echt and not glied and not leib else m.mix(R, (asp * .5,) * 3, (asp * 3.5,) * 3) if FILM and not glied and not leib else (asp, asp, asp)
    m.l(m.mix(G, ((.24, .24, .24) if echt else (GLANZ,) * 3), asp), m.b.inputs["Specular IOR Level"])
    m.l(m.math("MULTIPLY", G, 0 if echt else AUGE[0]), m.b.inputs["Coat Weight"]); m.b.inputs["Coat Roughness"].default_value = .06 if echt else AUGE[1]; m.b.inputs["Coat IOR"].default_value = AUGE[2]      # Auge: schwarz, nur kleine scharfe Glanzpunkte
    m.l(m.math("MULTIPLY", m.math("MULTIPLY", BEIN, BEIN), .07 if echt and glied else .02 if FILM else .05), m.b.inputs["Subsurface Weight"])
    m.b.inputs["Subsurface Radius"].default_value = (1, .55, .22); m.b.inputs["Subsurface Scale"].default_value = .012
    mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, 2.6); m.l(tc, mp.inputs[0])
    vo = m.n("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE"); m.l(mp.outputs[0], vo.inputs["Vector"]); vo.inputs["Scale"].default_value = (1600 if echt and not glied else 1250) * skala
    netz_ = m.math("MINIMUM", m.math("MULTIPLY", vo.outputs[0], 6), 1)
    h = m.math("ADD", m.math("MULTIPLY", netz_, .15 if echt and not glied else .38), m.math("ADD", m.math("MULTIPLY", m.noise(tc, 60 * skala, 3, .5), .35), m.math("MULTIPLY", fein, .25)))
    if echt and not glied:                           # flache Grübchen überall, bricht den breiten Glanz auf dem Scheitel
        h = m.math("ADD", h, m.math("MULTIPLY", m.noise(tc, 300, 4, .62), .9))
    if echt and not glied:                           # Kiefer mit feinen Längsriefen
        mr = m.n("ShaderNodeMapping"); mr.inputs["Scale"].default_value = (1, .10, 1); mr.inputs["Rotation"].default_value = (0, 0, 0); m.l(tc, mr.inputs[0])
        h = m.math("ADD", h, m.math("MULTIPLY", R, m.math("MULTIPLY", m.noise(mr.outputs[0], 420, 3, .55), 4.5)))
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .45 if echt else .30; bu.inputs["Distance"].default_value = (.00018, KORNUNG)[not glied] if FILM else (.0005 if echt else .0011, .000230 if echt else .000070)[not glied]
    h = m.math("MULTIPLY", h, m.math("SUBTRACT", 1, G))
    if FILM:                                         # Facetten des Auges, gröber als in echt, sonst fielen sie unter einen Bildpunkt
        va = m.n("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE"); m.l(tc, va.inputs["Vector"]); va.inputs["Scale"].default_value = 620; h = m.math("ADD", h, m.math("MULTIPLY", G, m.math("MULTIPLY", m.math("MINIMUM", m.math("MULTIPLY", va.outputs[0], 3), 1), 2.0)))
    m.l(h, bu.inputs["Height"])
    m.l(bu.outputs[0], m.b.inputs["Normal"])
    if (echt or FILM) and not glied and not leib:    # Auge aus dem Scan: nur ein Lichtpunkt oben auf jeder Linse. Im flachen Blick würde Fresnel das ganze Auge grau überziehen, darum dort tiefschwarz
        lw = m.n("ShaderNodeLayerWeight"); lw.inputs[0].default_value = .5; di = m.n("ShaderNodeBsdfDiffuse"); di.inputs[0].default_value = (.0030, .0024, .0020, 1) if FILM else (.0105, .0074, .0056, 1)
        mi, aus = m.n("ShaderNodeMixShader"), next(x for x in m.m.node_tree.nodes if x.type == "OUTPUT_MATERIAL"); dun = m.ramp(lw.outputs["Facing"], [(.30, (0, 0, 0)), (.72, (.94, .94, .94))])
        m.l(m.math("MULTIPLY", G, dun), mi.inputs[0]); m.l(m.b.outputs[0], mi.inputs[1]); m.l(di.outputs[0], mi.inputs[2]); m.l(mi.outputs[0], aus.inputs[0])
    return m.m


def kiefer_scan_mat():
    """Kiefer aus dem Scan: trockenes, raues Chitin. Feine Längsriefen in zwei Größen, Grübchen, fleckiges Rotbraun und kein Lack darüber, damit der Glanz in kleine Striche zerfällt"""
    m = Mat("kiefer_scan"); tc = m.n("ShaderNodeTexCoord").outputs["Object"]; z = m.n("ShaderNodeSeparateXYZ"); m.l(tc, z.inputs[0])
    zu = m.n("ShaderNodeCombineXYZ"); m.l(m.math("MULTIPLY", m.n("ShaderNodeObjectInfo").outputs["Random"], 9), zu.inputs[1]); vv = m.n("ShaderNodeVectorMath", operation="ADD"); m.l(tc, vv.inputs[0]); m.l(zu.outputs[0], vv.inputs[1]); tc = vv.outputs[0]      # links und rechts nicht spiegelgleich gemustert
    ver = m.n("ShaderNodeVectorMath", operation="ADD"); wo = m.n("ShaderNodeTexNoise"); wo.inputs["Scale"].default_value = 3.5; m.l(tc, wo.inputs["Vector"])
    sk = m.n("ShaderNodeVectorMath", operation="SCALE"); sk.inputs["Scale"].default_value = .16; m.l(wo.outputs["Color"], sk.inputs[0]); m.l(tc, ver.inputs[0]); m.l(sk.outputs[0], ver.inputs[1])      # Riefen laufen leicht geschwungen
    mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, .10); m.l(ver.outputs[0], mp.inputs[0])
    grob, zart = m.noise(mp.outputs[0], 17, 3, .6), m.noise(mp.outputs[0], 55, 3, .6); fleck, korn = m.noise(tc, 5, 5, .65), m.noise(tc, 60, 4, .7)
    col = m.ramp(z.outputs[2], [(.10, (.045, .0180, .0095)), (.36, (.108, .0480, .0250)), (.62, (.145, .0650, .0335)), (.88, (.080, .0340, .0172))])
    col = m.mix(m.ramp(fleck, [(.44, (0, 0, 0)), (.80, (.06, .06, .06))]), col, (.030, .0105, .0050)); col = m.mix(m.ramp(grob, [(.38, (.38, .38, .38)), (.54, (0, 0, 0))]), col, (.0160, .0062, .0034))
    rl = m.math("ADD", m.math("MULTIPLY", m.math("SUBTRACT", z.outputs[2], .306), .20), m.math("MULTIPLY", m.math("SUBTRACT", z.outputs[2], .66, clamp=True), .50))      # Verlauf der Zahnspitzen über die Länge: nur die Zähne selbst sind dunkel
    kau = m.math("MULTIPLY", m.math("SUBTRACT", m.math("SUBTRACT", -.530, z.outputs[0]), rl, clamp=True), 15, clamp=True); col = m.mix(kau, col, (.0240, .0096, .0054))
    if FILM:                                         # im Film ist der Mund klein: hell wäre er ein rosa Fleck
        col = m.mix(.15, (0, 0, 0), col)
    m.l(col, m.b.inputs["Base Color"])
    m.l(m.math("ADD", .13, m.math("MULTIPLY", korn, .24)), m.b.inputs["Roughness"]); m.b.inputs["Specular IOR Level"].default_value = .25 if FILM else .65
    vo = m.n("ShaderNodeTexVoronoi"); vo.inputs["Scale"].default_value = 11; m.l(tc, vo.inputs["Vector"]); gr = m.math("MINIMUM", m.math("MULTIPLY", vo.outputs[0], 5), 1)      # Grübchen, aus denen die Borsten kommen
    h = m.math("ADD", m.math("ADD", m.math("MULTIPLY", grob, .12), m.math("MULTIPLY", zart, .60)), m.math("ADD", m.math("MULTIPLY", korn, .16), m.math("MULTIPLY", gr, .30)))
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .7; bu.inputs["Distance"].default_value = .009; m.l(h, bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


def kiefer_mat():
    """rotbraun, zur Kaukante fast schwarz, Riefen längs"""
    m = Mat("kiefer"); tc = m.n("ShaderNodeTexCoord").outputs["Object"]; mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, .16); m.l(tc, mp.inputs[0])
    z = m.n("ShaderNodeSeparateXYZ"); m.l(tc, z.inputs[0]); rief = m.noise(mp.outputs[0], 34, 4, .65); kante = m.n("ShaderNodeMix", data_type="RGBA"); kante.inputs[7].default_value = (.007, .0026, .0014, 1)
    m.l(m.mix(m.math("MULTIPLY", rief, .32), m.ramp(z.outputs[2], [(q_, tuple(x_ * (.5 if FILM else 1) for x_ in c_)) for q_, c_ in ((.05, (.034, .0112, .0036)), (.50, (.082, .0250, .0060)), (.80, (.022, .0068, .0025)), (.96, (.006, .0024, .0014)))]), (.012, .005, .003)), kante.inputs[6]); m.l(m.math("MULTIPLY", m.math("SUBTRACT", -.22, z.outputs[0], clamp=True), 5, clamp=True), kante.inputs[0]); m.l(kante.outputs[2], m.b.inputs["Base Color"])          # Kaukante fast schwarz
    m.l(m.math("ADD", .10 if FILM else .30, m.math("MULTIPLY", rief, .10)), m.b.inputs["Roughness"]); m.b.inputs["Specular IOR Level"].default_value = .25; m.b.inputs["Coat Weight"].default_value = .22; m.b.inputs["Coat Roughness"].default_value = .20; m.b.inputs["Coat IOR"].default_value = 1.5; m.l(m.n("ShaderNodeNewGeometry").outputs["Normal"], m.b.inputs["Coat Normal"])      # klarer, ruhiger Glanz über den Riefen
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .28; bu.inputs["Distance"].default_value = .006 if FILM else .0035; m.l(m.math("ADD", m.math("MULTIPLY", rief, .5), m.math("MULTIPLY", m.noise(tc, 46 if FILM else 210, 3, .6), 1.1)), bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])      # Riefen und Grübchen
    return m.m


def haar_mat(name="haar", col=(.17, .128, .085)):
    m = Mat(name)
    m.b.inputs["Base Color"].default_value = (*col, 1)
    m.b.inputs["Roughness"].default_value = .33
    m.b.inputs["Specular IOR Level"].default_value = .8
    m.b.inputs["Transmission Weight"].default_value = 0
    tr, mx = m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader")
    tr.inputs[0].default_value = (*[min(1, x * 1.6) for x in col], 1)
    mx.inputs[0].default_value = .35
    m.l(m.b.outputs[0], mx.inputs[1]); m.l(tr.outputs[0], mx.inputs[2]); m.l(mx.outputs[0], m.out.inputs[0])
    return m.m


TOENUNG = (.90, .855, .78)                          # Durchlass der Flügelhaut: rauchig bernsteinfarben, der Film stellt sie je Szene
AUGENFARBE = (.0036, .0030, .0028)
AUGRAU, AUGSPEC = .30, .22                          # Auge im Film: Rauheit und Spiegelung unter der dünnen Glanzschicht
DUNKEL = 1.0                                        # Grundfarbe des Panzers im Film dunkler (1 = unverändert)
AUGE = (.24, .11, 1.28)                             # Glanz auf dem Auge: Stärke, Rauheit, Brechung
REGLER = []                                       # (Nodes, Trübung, Durchlass) je Flügelhaut: der Film macht den schlagenden Flügel dichter als den ruhenden
ADER = .94                                         # Deckung der Adern; im Schlag weniger, sonst stehen sie als Borsten am Gelenk
HAUTRAU = .07
KOPF = 1.10                                         # Größe des Königinnenkopfs
NICK, KIEFERHANG = (24, 26), 28                     # Königin: Neigung des Gesichts nach unten am Boden und zusätzlich im Flug, Kiefer dazu (Grad)
KNIE = .16                                          # wie weit die Knie der Königin nach außen stehen (von oben gesehen verschwindet die Schiene sonst)
RAUH = 0.0                                          # Zuschlag auf die Rauheit des Panzers
HAARHELL, LEIBHAAR = 1.0, .85                       # Helligkeit der Härchen, Dichte am Hinterleib der Königin
SPREIZ = .10                                        # wie weit gefaltete Flügel zur Seite stehen
KNITTER = .032                                     # wie knittrig die Haut ist
RANDGLANZ = .15                                    # Spiegelung im flachen Blickwinkel
TRUEB = 1.0                                        # Anteil des Belags auf der Haut
HEBEN = .10                                        # wie steil gefaltete Flügel über dem Hinterleib stehen
GLANZ, KORNUNG, BRUSTHAAR = .30, .00011, .22       # Spiegelung des Panzers, Tiefe der feinen Narbung, Flaum auf der Brust
FLAUM = 1.0                                           # Dicke des feinen Flaums der Königin: zu viel davon macht sie im Himmelslicht braun
KOPFHAAR, KOPFRAU = .20, .045                     # Dichte des Flaums am Kopf der Königin, zusätzliche Rauheit dort
FUSSDICKE = .62
AMBODEN = False                                    # am Boden schlagen die Flügel nur nach oben, sonst fahren sie durch die Erde
HAUTGLANZ = .019                                   # Spiegelung der Haut bei senkrechtem Blick
SCHLEIER = 0.0                                     # im Flug mehr: der schlagende Flügel verteilt sich über den ganzen Fächer


def haut_mat(k):
    """Flügel aus einem Stück: dünne, leicht milchige Haut mit Seidenglanz und zartem Schiller, bernsteinfarbene Adern im selben Blatt (Bild aus ameise.fluegel_bild)"""
    m = Mat("fluegelhaut%d" % k)
    W, H, LG, Q0, QB = A.FBILD
    tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    se = m.n("ShaderNodeSeparateXYZ"); m.l(tc, se.inputs[0])
    uv = m.n("ShaderNodeCombineXYZ")
    laenge = m.math("MULTIPLY", se.outputs[1], -1)
    m.l(m.math("DIVIDE", laenge, LG), uv.inputs[0]); m.l(m.math("DIVIDE", m.math("SUBTRACT", se.outputs[0], Q0), QB), uv.inputs[1])
    im = m.n("ShaderNodeTexImage", extension="EXTEND", interpolation="Cubic"); im.image = bpy.data.images.load(A.fluegel_bild(k)); im.image.colorspace_settings.name = "Non-Color"
    m.l(uv.outputs[0], im.inputs[0])
    sp = m.n("ShaderNodeSeparateColor"); m.l(im.outputs[0], sp.inputs[0])
    ader, dunkel, hoehe = sp.outputs[0], sp.outputs[1], sp.outputs[2]
    wurzel = m.math("SUBTRACT", 1, m.math("MULTIPLY", laenge, 2.6), clamp=True)
    # Relief: Adern stehen vor, Haut wellt sich, darauf tausende Härchen
    mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, .38, 1); m.l(tc, mp.inputs[0])
    haerchen = m.noise(mp.outputs[0], 420, 2, .6)
    b1 = m.n("ShaderNodeBump"); b1.inputs["Strength"].default_value = .20; b1.inputs["Distance"].default_value = .012; m.l(hoehe, b1.inputs["Height"])
    b0 = m.n("ShaderNodeBump"); b0.inputs["Strength"].default_value = .9; b0.inputs["Distance"].default_value = KNITTER; m.l(m.noise(mp.outputs[0], 5, 2, .5), b0.inputs["Height"]); m.l(b0.outputs[0], b1.inputs["Normal"])          # knittrige Haut: der Himmel spiegelt sich fleckig statt als grauer Belag
    b2 = m.n("ShaderNodeBump"); b2.inputs["Strength"].default_value = .22; b2.inputs["Distance"].default_value = .0012; m.l(haerchen, b2.inputs["Height"]); m.l(b1.outputs[0], b2.inputs["Normal"])
    # Haut
    klar = m.n("ShaderNodeBsdfTransparent"); klar.inputs[0].default_value = TOENUNG + (1,)          # bernsteinfarben getönt: vor hellem Grund sichtbar, vor dunklem nicht milchig
    f_ = m.mix(wurzel, (.36, .325, .28) if SCHLEIER < .03 else (.60, .57, .51), (.27, .16, .07))
    di, tl = m.n("ShaderNodeBsdfDiffuse"), m.n("ShaderNodeBsdfTranslucent")
    for q in (di, tl):
        m.l(f_, q.inputs[0]); m.l(b2.outputs[0], q.inputs["Normal"])
    trueb = m.n("ShaderNodeMixShader"); trueb.inputs[0].default_value = .45; m.l(di.outputs[0], trueb.inputs[1]); m.l(tl.outputs[0], trueb.inputs[2])
    a = m.n("ShaderNodeMixShader")
    tr_ = m.math("ADD", .004 * TRUEB + SCHLEIER, m.math("ADD", m.math("MULTIPLY", m.noise(tc, 7, 4, .6), .018 * TRUEB), m.math("MULTIPLY", wurzel, .07 * TRUEB)), clamp=True); m.l(tr_, a.inputs[0]); REGLER.append((m.m.node_tree, tr_.node.inputs[0], klar.inputs[0]))
    m.l(klar.outputs[0], a.inputs[1]); m.l(trueb.outputs[0], a.inputs[2])
    lw = m.n("ShaderNodeLayerWeight"); lw.inputs[0].default_value = .35; m.l(b1.outputs[0], lw.inputs["Normal"])
    dick = m.math("ADD", m.math("MULTIPLY", hoehe, 2.2), m.math("ADD", m.math("MULTIPLY", m.noise(tc, 4.0, 2), 1.6), m.math("MULTIPLY", lw.outputs["Facing"], 1.0)))
    schiller = m.ramp(m.math("FRACT", dick), [(0, (.95, .55, .70)), (.2, (.95, .82, .42)), (.42, (.48, .92, .60)), (.62, (.42, .70, 1.0)), (.82, (.78, .52, .95)), (1, (.95, .55, .70))])
    gl = m.n("ShaderNodeBsdfAnisotropic"); m.l(m.mix(.07, (.95, .92, .85), schiller), gl.inputs["Color"]); gl.inputs["Roughness"].default_value = HAUTRAU; m.l(b2.outputs[0], gl.inputs["Normal"])
    b = m.n("ShaderNodeMixShader"); m.l(m.math("ADD", m.math("ADD", HAUTGLANZ * .32, m.math("MULTIPLY", HAUTGLANZ * 11, m.math("SUBTRACT", m.noise(tc, 3.4, 2, .5), .50, clamp=True), clamp=True)), m.math("MULTIPLY", m.math("POWER", lw.outputs["Facing"], 3.0), RANDGLANZ), clamp=True), b.inputs[0]); m.l(a.outputs[0], b.inputs[1]); m.l(gl.outputs[0], b.inputs[2])
    # Adern: durchscheinendes Chitin
    vf = m.mix(dunkel, (.019, .0115, .0065), (.008, .0050, .0030))
    if FILM and DUNKEL < .5:                         # in voller Sonne lägen sie sonst als rote Drähte auf dem schwarzen Hinterleib
        vf = m.mix(.45, (0, 0, 0), vf)
    vd = m.n("ShaderNodeBsdfDiffuse"); m.l(vf, vd.inputs[0])                          # matt ohne Glanz: im Streiflicht wurden die Adern sonst zu weißen Streifen
    vt = m.n("ShaderNodeBsdfTranslucent"); m.l(m.mix(dunkel, (.026, .0135, .0065), (.008, .0042, .0022)), vt.inputs[0])
    v = m.n("ShaderNodeMixShader"); v.inputs[0].default_value = .45; m.l(vd.outputs[0], v.inputs[1]); m.l(vt.outputs[0], v.inputs[2])
    e = m.n("ShaderNodeMixShader"); m.l(m.math("MULTIPLY", m.math("SUBTRACT", m.math("MULTIPLY", ader, 1.09), .09, clamp=True), ADER), e.inputs[0]); m.l(b.outputs[0], e.inputs[1]); m.l(v.outputs[0], e.inputs[2]); m.l(e.outputs[0], m.out.inputs[0])
    return m.m


def netz(name, v, f, n=None, c=None, mats=(), glatt=True):
    """v, n in Teil-Achsen (x Seite, y oben, z vorne) -> Blender-Mesh (x, z, y): gespiegelt, darum Umlauf drehen"""
    me = bpy.data.meshes.new(name)
    v = np.asarray(v, np.float32)[:, [0, 2, 1]]; f = np.asarray(f)[:, ::-1]
    me.vertices.add(len(v)); me.vertices.foreach_set("co", v.ravel())
    me.loops.add(f.size); me.loops.foreach_set("vertex_index", np.ascontiguousarray(f, np.int32).ravel())
    me.polygons.add(len(f)); me.polygons.foreach_set("loop_start", np.arange(len(f), dtype=np.int32) * 3)
    me.polygons.foreach_set("use_smooth", np.full(len(f), glatt))
    if c is not None:
        a = me.color_attributes.new("Maske", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.asarray(c, np.float32).ravel())
    me.update()
    if n is not None:
        me.normals_split_custom_set_from_vertices(np.asarray(n)[:, [0, 2, 1]].tolist())
    for m in mats:
        me.materials.append(m)
    return me


def fell(name, h, w, mat):
    """h (k, 5, 3) in Blender-Achsen des Teils"""
    cu = bpy.data.hair_curves.new(name)
    cu.add_curves([h.shape[1]] * len(h))
    cu.points.foreach_set("position", np.ascontiguousarray(h[..., [0, 2, 1]], np.float32).ravel())
    r = cu.attributes.get("radius") or cu.attributes.new("radius", "FLOAT", "POINT")
    r.data.foreach_set("value", np.ascontiguousarray(w, np.float32).ravel())
    cu.materials.append(mat)
    return cu


def ader_mat():
    """dunkelbraun und matt: mit Glanz wurde die Ader im Streiflicht der tiefen Sonne ein weißer Streifen"""
    m = Mat("ader"); d, t, x = m.n("ShaderNodeBsdfDiffuse"), m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader")
    d.inputs[0].default_value, t.inputs[0].default_value, x.inputs[0].default_value = (.026, .013, .006, 1), (.05, .022, .008, 1), .3
    m.l(d.outputs[0], x.inputs[1]); m.l(t.outputs[0], x.inputs[2]); m.l(x.outputs[0], m.out.inputs[0])
    return m.m


def fluegel_netze(ader):
    """[(Vorderflügel, Adern), (Hinterflügel, Adern)] als Meshes; Teil-Achsen, Länge 1 nach -z, Vorderrand +x"""
    from scipy.interpolate import splprep, splev
    from scipy.spatial import Delaunay
    from matplotlib.path import Path
    D = A.fluegel()
    r = []

    def welle(x, z):
        return .0035 * np.sin(x * 46 + z * 5) * np.exp(-z * 1.1) + .003 * np.sin(z * 5 + 1) * x * 4 - .028 * z ** 2 + .0012 * np.sin(x * 25 - z * 14) * z
    for um, av in ((D["V"], D["AV"]), (D["H"], D["AH"])):
        tck, _ = splprep(np.vstack([um, um[:1]]).T, s=0, per=True)
        R = np.array(splev(np.linspace(0, 1, 260, endpoint=False), tck)).T          # (Länge, quer)
        gx, gz = np.meshgrid(np.arange(-.34, .1, .0075), np.arange(0, 1.02, .0095))
        P = np.stack([gz.ravel(), gx.ravel()], 1)
        pa = Path(R)
        P = np.vstack([R, P[pa.contains_points(P, radius=-.004)]])
        T = Delaunay(P).simplices
        T = T[pa.contains_points(P[T].mean(1))]
        # einheitlicher Umlauf
        a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
        k = (b - a)[:, 0] * (c - a)[:, 1] - (b - a)[:, 1] * (c - a)[:, 0] < 0
        T[k] = T[k][:, ::-1]
        k = len(r)
        me = netz("haut", np.stack([P[:, 1], welle(P[:, 1], P[:, 0]), -P[:, 0]], 1), T, mats=[haut_mat(k)])
        # nur das kräftige Band am Vorderrand ist ein eigener Körper, damit der Flügel auch von der Kante aus Halt hat
        s = A.Netz()
        for q, w0, w1, dk in (av[:2] if k == 0 else av[:1]):
            tk, _ = splprep(np.array(q, float).T, s=0, k=3); q = np.array(splev(np.linspace(0, 1, 60), tk)).T
            d_ = np.linspace(w0, w1, 60) * .25 * np.sqrt(np.clip((1.002 - np.linspace(0, 1, 60)) / .55, 0, 1))      # läuft in die gezeichnete Ader aus, sonst sieht das Ende abgeschnitten aus
            s.rohr(np.stack([q[:, 1], welle(q[:, 1], q[:, 0]), -q[:, 0]], 1), np.stack([d_, d_ * .62], 1), 9, (0, 0, 0, .55))
        q = np.vstack([R, R[:1]]); u_ = np.clip(q[:, 0] / .12, .25, 1)          # feiner dunkler Saum rundherum: ohne ihn hat die klare Haut keinen Rand
        s.rohr(np.stack([q[:, 1], welle(q[:, 1], q[:, 0]), -q[:, 0]], 1), np.stack([.0017 * u_, .0012 * u_], 1), 7, (0, 0, 0, .55))
        s.fertig()
        r.append((me, netz("adern", s.v, s.f, s.n, s.c, [ader])))
    return r


def _mitte(z, y):
    """Mittellinie eines Rohrs: Stützstellen und Mittelwerte"""
    k = np.linspace(z.min(), z.max(), 40); i = np.clip(np.digitize(z, k) - 1, 0, 38); n = np.bincount(i, minlength=39); m = np.bincount(i, y, 39) / np.maximum(n, 1); g_ = n > 0
    return (k[:-1] + k[1:])[g_] / 2, m[g_]


def nrm(v):
    return v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-12)


def dot(a, b):
    return (a * b).sum(-1, keepdims=True)


def B(p):
    """Sim (x rechts, y oben, z hinten) -> Blender (x, z, y)"""
    return np.asarray(p, float)[..., [0, 2, 1]]


def Bv(p):
    return Vector((p[0], p[2], p[1]))


def dreh(v, k, a):
    """v um Einheitsachse k drehen, a (T, 1) oder Zahl"""
    return v * np.cos(a) + np.cross(k, v) * np.sin(a) + k * dot(k, v) * (1 - np.cos(a))


def lage(at, fwd, up, sx, sy, sz):
    """Zeitreihen (T, 3) in Blender-Achsen -> (Ort, Quaternion wxyz, Größe); Teile liegen als (Seite, vorne, oben)"""
    from scipy.spatial.transform import Rotation
    f = nrm(fwd)
    u = up - f * dot(up, f)
    u = np.where(np.linalg.norm(u, axis=-1, keepdims=True) > 1e-6, u, np.cross(f, [1.0, .3, .2]))
    u = nrm(u)
    M = np.stack([np.cross(f, u), f, u], -1)
    q = Rotation.from_matrix(M).as_quat()[:, [3, 0, 1, 2]]
    v = np.where((q[1:] * q[:-1]).sum(1) < 0, -1.0, 1.0)
    q[1:] *= np.cumprod(v)[:, None]
    n = len(f)
    g = np.stack([np.broadcast_to(np.asarray(x, float).reshape(-1), (n,)) for x in (sx, sz, sy)], 1)
    return np.broadcast_to(at, f.shape), q, g


def beine(J, T, fwd, up, G, art, luft):
    """Haltung nach Fotos: am Boden stehen die Knie nur wenig über dem Rücken und weiter außen, im Flug hängen die Beine angewinkelt nach hinten"""
    J = np.array(J, float); up = nrm(up - fwd * dot(up, fwd)); sv = np.cross(fwd, up)
    ruhe = [((.052, -.020, .058), (.004, -.062, -.050)), ((.070, -.024, -.022), (.012, -.060, -.105)), ((.056, -.010, -.082), (.012, -.034, -.170))]
    wank = np.random.default_rng(int(abs(J[0, 0, 0] * 1e4)) % 99991).normal(0, .010, (6, 2, 3))          # jedes Bein hängt ein wenig anders
    vorne = [np.argsort([-float(dot(J[0, k * 3] - T[0], fwd[0])[0]) for k in range(6)])[i] // 1 for i in range(6)]
    for rang, k in enumerate(vorne):
        h, kn, fu = J[:, k * 3].copy(), J[:, k * 3 + 1].copy(), J[:, k * 3 + 2].copy()
        sd = np.sign(dot(h - T, sv)); c = kn - h
        hoch = np.maximum(dot(c, up), 0); quer = c - up * dot(c, up)
        b = kn - up * hoch * (.42 if art == "K" else .30) + quer * (KNIE if art == "K" else .16)
        a_, f_ = np.array(ruhe[rang // 2]) + wank[rang]
        w = lambda q: (sv * sd * q[0] + up * q[1] + fwd * q[2]) * G
        k_ = h + w(a_); u_ = k_ + w(f_)
        J[:, k * 3 + 1] = b * (1 - luft) + (k_ * .88 + kn * .12) * luft
        J[:, k * 3 + 2] = fu * (1 - luft) + (u_ * .88 + fu * .12) * luft
    return J


def ameise_teile(t):
    """t: Zeitreihen in Blender-Achsen, je (T, 3): kopf, brust, leib, auf, vor, kopfvor, kopfauf; gelenke (T, 24, 3); art 'K'/'A'/'M', g Größe,
    luft (T, 1) 0/1. Rückgabe: Liste (Teilname, Lage)"""
    art, G = t["art"], t["g"]
    H, T, L, up, fwd = t["kopf"], t["brust"], t["leib"], nrm(t["auf"]), nrm(t["vor"])
    if art == "M":
        H = T + (H - T) * .84
        t = dict(t, gelenke=np.array(t["gelenke"], float)); f_ = nrm(t["kopfvor"]); a_ = nrm(t["kopfauf"] - f_ * dot(t["kopfauf"], f_)); s_ = np.cross(f_, a_)
        for i in (18, 21):                               # Fühler sitzen in den Gruben des kleinen Kopfs statt davor in der Luft
            q = t["gelenke"]; q[:, i:i + 3] += (H + (s_ * .0102 * np.sign(dot(q[:, i] - t["kopf"], s_)) + a_ * .0075 + f_ * .0095) * G - q[:, i])[:, None]
    kf = nrm(t["kopfvor"]); ka = nrm(t["kopfauf"] - kf * dot(t["kopfauf"], kf))
    if "kiefer" not in t and art != "M":             # Gesicht schaut wie bei echten Tieren schräg nach vorn unten; die Fühler sitzen weiter in ihren Gruben
        w = math.radians(NICK[0] if art == "K" else 24) + math.radians(NICK[1] if art == "K" else 26) * t["luft"]; k0, a0 = kf, ka
        kf, ka = k0 * np.cos(w) - a0 * np.sin(w), k0 * np.sin(w) + a0 * np.cos(w); t = dict(t, gelenke=np.array(t["gelenke"], float))
        for i in (18, 21):
            v = t["gelenke"][:, i] - H; t["gelenke"][:, i] = H + (v + (kf - k0) * dot(v, k0) + (ka - a0) * dot(v, a0)) * (KOPF if art == "K" else 1)
    import scan
    echt = scan.AN and art == "A"
    if echt:                                             # Fühler sitzen genau in den Gelenken des Scans und haben ihre echte Länge
        t = dict(t, gelenke=np.array(t["gelenke"], float)); ks_ = np.cross(kf, ka)
        for i, p in ((18, scan.FUEHLER[1]), (21, scan.FUEHLER[0])):
            q = t["gelenke"]; a_, e_, s_ = q[:, i].copy(), q[:, i + 1].copy(), q[:, i + 2].copy()
            q[:, i] = H + (ks_ * abs(p[0]) * np.sign(dot(a_ - H, ks_)) + ka * (p[1] - .0004) + kf * p[2]) * G
            q[:, i + 1] = q[:, i] + nrm(e_ - a_) * scan.LANG["Schaft"] * G; q[:, i + 2] = q[:, i + 1] + nrm(s_ - e_) * scan.LANG["Geissel"] * G
    if scan.AN and art == "K":                           # Königin: Fühler in den Gruben des umgeformten Scankopfs, der Ellbogen rückt mit
        t = dict(t, gelenke=np.array(t["gelenke"], float)); ks_ = np.cross(kf, ka)
        for i, p in ((18, scan.FUEHLER[1]), (21, scan.FUEHLER[0])):
            q = t["gelenke"]; a_ = q[:, i].copy(); p = scan.koenigin_form(p) * [1.03 * KOPF, 1.13 * KOPF, KOPF]
            q[:, i] = H + (ks_ * abs(p[0]) * np.sign(dot(a_ - H, ks_)) + ka * p[1] + kf * p[2]) * G; q[:, i + 1] += q[:, i] - a_
            v_ = q[:, i + 2] - q[:, i + 1]; ls_ = np.linalg.norm(q[:, i + 1] - q[:, i], axis=1, keepdims=True); lg_ = np.linalg.norm(v_, axis=1, keepdims=True)
            q[:, i + 2] = q[:, i + 1] + v_ * (1 + t["luft"] * (np.maximum(1.30 * ls_ / lg_, 1) - 1))          # im Flug hat die Geißel ihre volle Länge, am Boden bleibt die Spitze, wo sie tastet
    r = [("Kopf" + art, lage(H, kf, ka, *([G * KOPF * 1.03, G * 1.13 * KOPF, G * KOPF] if art == "K" else [G] * 3))), ("Brust" + art, lage(T, fwd, up, G * (1.07 if art == "K" else 1), G * (1.08 if art == "K" else 1), G))]
    a, b = T + fwd * (.040 * G), H - kf * ({"K": .026, "A": .024, "M": .018}[art] * G) - ka * (.004 * G)      # Hals: der Kopf sitzt sichtbar auf einem kurzen dunklen Stiel
    r.append(("Schenkel", lage(a, b - a, up, .0165 * G, .0165 * G, np.linalg.norm(b - a, axis=1) / 9.0)))
    L = L - nrm(T - L) * ({"K": .014, "A": .0, "M": .0}[art] * G)
    gv = nrm(T - L)
    r.append(("Leib" + art, lage(L, gv, up, G, G, G)))
    a, b = T - fwd * ({"K": .094, "A": .062, "M": .075}[art] * G), L + gv * ({"K": .088, "A": .078, "M": .066}[art] * G)
    ln = np.linalg.norm(a - b, axis=-1, keepdims=True)
    ri = np.where(dot(a - b, fwd) > .25 * ln, nrm(a - b), fwd)
    r.append(("Stiel", lage((a + b) * .5 - up * .002 * G, ri, up, G * .98, G * .98, G * np.clip(ln / (.030 * G), .85, 1.6))))
    gm = {"K": .92 * KOPF, "A": 1.05, "M": .62}[art]
    kl = .037 * G * {"K": .88 * KOPF, "A": 1.05, "M": .5}[art]
    ks = np.cross(kf, ka); w = math.radians(KIEFERHANG if art == "K" else 0); km, ko = kf * np.cos(w) - ka * np.sin(w), ka * np.cos(w) + kf * np.sin(w)      # Königin: Kiefer hängen im Profil nach unten statt wie ein Schnabel vorzustehen
    auf_ = t.get("kiefer", t.get("spalt", 0.0))          # spalt: leicht offen, ohne die Kopfhaltung der Trägerin
    ausK = scan.AN and art == "K"                        # Königin: umgeformter Scankopf mit den Kiefern aus dem Scan
    if echt:                                             # Gelenk und Neigung der Kiefer wie im Scan
        gm = 1.12; kl = .0385 * G; w = math.radians(17); km, ko = kf * np.cos(w) - ka * np.sin(w), ka * np.cos(w) + kf * np.sin(w)
    for sd in (1, -1) if not echt and not ausK else ():
        an = H + kf * (.0370 * gm * G) + ks * (sd * .0205 * gm * G) - ka * ((.0040 + (.0021 * sd if "spalt" in t else 0)) * gm * G)
        w = sd * (-.36 + auf_ + ((-.13 if sd > 0 else .03) if "spalt" in t else 0) + (0 if sd > 0 else .06 * np.clip(1 - np.asarray(auf_) / .2, 0, 1)))         # geschlossen liegt der eine über dem anderen
        r.append(("Kiefer", lage(an, km * np.cos(w) + ks * np.sin(w), ko, sd * kl, kl, kl * (.86 if "spalt" in t else 1))))
    if echt:                                             # Kiefer aus dem Scan: geschlossen liegt der eine über dem anderen
        for sd in (1, -1):
            w = np.asarray(auf_) + .15 if sd > 0 else .15 - np.asarray(auf_); an = H + kf * (.0405 * G) + ks * ((.0197 if sd > 0 else -.0205) * G) - ka * ((.0044 if sd > 0 else .0062) * G)      # Ort, Größe und Neigung genau wie im Scan
            ne = math.radians(16.5 if sd > 0 else -7); km, ko = kf * np.cos(ne) - ka * np.sin(ne), ka * np.cos(ne) + kf * np.sin(ne)      # der untere taucht zur Spitze hin unter den oberen
            r.append(("KieferA", lage(an, km * np.cos(w) + ks * np.sin(w), ko, sd * .0370 * G, (.0370 if sd > 0 else .0385) * G, (.0315 if sd > 0 else .0335) * G)))
    if ausK:
        fk = np.array([1.03 * KOPF, 1.13 * KOPF, KOPF])
        for sd in (1, -1):                               # dieselbe Lage wie im Scan, mit dem Kopf auf die Maße der Königin umgeformt
            w = np.asarray(auf_) + .15 if sd > 0 else .15 - np.asarray(auf_); p = scan.koenigin_form((.0197 if sd > 0 else -.0205, -(.0044 if sd > 0 else .0054), .0405)) * fk; an = H + (kf * p[2] + ks * p[0] + ka * p[1]) * G
            ne = math.radians(16.5 if sd > 0 else -5); km, ko = kf * np.cos(ne) - ka * np.sin(ne), ka * np.cos(ne) + kf * np.sin(ne)
            r.append(("KieferA", lage(an, km * np.cos(w) + ks * np.sin(w), ko, sd * .0370 * scan.KM[0] * fk[0] * G, (.0370 if sd > 0 else .0385) * scan.KM[1] * fk[1] * G, (.0315 if sd > 0 else .0335) * scan.KM[2] * fk[2] * G)))
    J = beine(t["gelenke"], T, fwd, up, G, art, t["luft"])
    if echt:                                             # Beine beginnen an den Hüftspitzen des Scans
        ob = nrm(up - fwd * dot(up, fwd)); sx = np.cross(fwd, ob)
        for se, sd in enumerate((1, -1)):
            ks = sorted((k for k in range(6) if float(dot(J[0, k * 3] - T[0], sx[0])[0]) * sd > 0), key=lambda k: -float(dot(J[0, k * 3] - T[0], fwd[0])[0]))
            for k, p in zip(ks, scan.HUEFTEN[se]):
                J[:, k * 3] = T + (sx * p[0] + ob * p[1] + fwd * p[2]) * G
    dk = G * {"K": .0104, "A": .0100, "M": .0074}[art]
    for k in range(6):
        h, kn, fu = J[:, k * 3], J[:, k * 3 + 1], J[:, k * 3 + 2]
        r.append(("Schenkel", lage(h, kn - h, up, dk, dk, np.linalg.norm(kn - h, axis=1) / 9.0)))
        # Schiene und Fuß: der Fuß liegt am Boden flacher als die Schiene, im Flug hängt er nach
        c = fu - kn; Lg = np.linalg.norm(c, axis=1, keepdims=True); e = nrm(c)
        fl = 1 - t["luft"] if FILM else 0.0; l1, l2 = Lg * (.53 + .02 * fl), Lg * (.52 + .05 * fl)          # am Boden liegen die Fußglieder flacher auf
        x = (l1 * l1 - l2 * l2 + Lg * Lg) / (2 * Lg); hh = np.sqrt(np.maximum(0, l1 * l1 - x * x))
        q = nrm(-up + e * dot(up, e)) * (1 - 2 * t["luft"])
        fg = kn + e * x + q * hh
        r.append(("Schiene", lage(kn, fg - kn, up, dk * .82, dk * .82, np.linalg.norm(fg - kn, axis=1) / 9.5)))
        r.append(("Fuss", lage(fg, fu - fg, up, dk * FUSSDICKE, dk * FUSSDICKE, np.linalg.norm(fu - fg, axis=1) / 13.0)))
    for k in range(2):
        b_, e_, sp = J[:, 18 + k * 3], J[:, 19 + k * 3], J[:, 20 + k * 3]
        r.append(("Schaft", lage(b_, e_ - b_, up, dk * .60, dk * .60, np.linalg.norm(e_ - b_, axis=1) / 11.0)))
        r.append(("Geissel", lage(e_, sp - e_, up, dk * (.62 if echt or ausK else .80), dk * (.62 if echt or ausK else .80), np.linalg.norm(sp - e_, axis=1) / 11.0)))
    return r


def fluegel_teile(T, fwd, up, G, art, sd, offen, schlag, phase):
    """Vorder- und Hinterflügel einer Seite (sd = -1 links, 1 rechts); offen, schlag, phase (T, 1)"""
    fwd = nrm(fwd); up = nrm(up - fwd * dot(up, fwd)); sv = np.cross(fwd, up)
    LW = {"K": .60, "M": .50}[art] * G
    k = {"K": 1.0, "M": .8}[art]
    at = T + up * (.0325 * k * G) + fwd * (.003 * k * G) + sv * (sd * (.0410 if art == "K" else .0345) * k * G)
    yaw = 1.45 * offen + .22 * schlag * np.sin(phase) + SPREIZ * (1 - np.clip(offen, 0, 1)) + .10 * np.clip(offen, 0, 1)
    lift = (.34 if AMBODEN else .04) * offen + schlag * ((.52 + .46 * np.cos(phase)) if AMBODEN else (.10 + .92 * np.cos(phase))) + (1 - np.clip(offen * 3, 0, 1)) * (.02)
    back = -fwd * np.cos(yaw) + sv * (sd * np.sin(yaw))
    nor = up * 1.0 + sv * (sd * .30 * (1 - np.clip(offen * 2, 0, 1)))
    # gefaltet liegen die Flügel dachartig über dem Hinterleib
    back = back + up * ((1 - np.clip(offen * .8, 0, 1)) * HEBEN)
    back = dreh(back, fwd, -sd * lift); nor = dreh(nor, fwd, -sd * lift)
    back = nrm(back); nor = nrm(nor - back * dot(nor, back))
    twist = sd * schlag * .65 * np.sin(phase)
    nor = nrm(dreh(nor, back, twist))
    w2 = sd * (.20 * np.clip(offen, 0, 1) + .02)
    b2 = nrm(dreh(back, nor, w2))
    return [("FluegelV", lage(at + nor * (.004 * LW), -back, nor, sd * LW, LW, LW)), ("FluegelH", lage(at - nor * (.004 * LW) - fwd * (.012 * G), -b2, nor, sd * LW * .98, LW * .98, LW * .98))]


KAHL = dict(Schenkel=9.0, Schiene=9.0, Schaft=9.0, KopfA=.0003, KopfK=.0003, LeibA=.0002, BrustA=.00022, LeibK=.0002, BrustK=.0002, LeibM=.0002)      # Dicke in cm, ab der eine Borste stehen bleibt
HAARDICKE = dict(Schenkel=.48, Schiene=.50, Schaft=.45, KopfK=.36, BrustA=.26, KopfM=1, BrustM=1, LeibM=1, BrustK=.45, LeibK=.7)          # die Teile aus nah.py sind für die Nähe zu grob behaart


SCAN_TEILE = globals().get("SCAN_TEILE", ())          # setzt scan.py, je nach Reihenfolge der Importe schon vor dieser Zeile


class Zoo:
    """Bringt Körperteile als Objekte in die Szene; Bewegung als Schlüsselbilder"""

    def __init__(s, sammlung):
        s.co = sammlung
        s.pan, s.ha = chitin(), haar_mat(col=tuple(c * HAARHELL for c in ((.115, .078, .045) if FILM else (.150, .115, .075))))
        global RAUH
        s.panL, s.panK, alt = chitin("chitin_glied", True, .05), kiefer_mat(), RAUH
        if FILM:                                             # der Kopf ist matter als der Rumpf: das Licht zeichnet Flächen statt einer Glaskugel
            RAUH = alt + KOPFRAU
        s.echt = {g: chitin("chitin_scan_%d" % g, g, .05 if g else 1.0, echt=True) for g in (False, True)}
        s.panL, s.panK = chitin("chitin_glied", True, .05), kiefer_mat(); s.panKA = kiefer_scan_mat(); s.leib = chitin("chitin_scan_leib", echt=True, leib=True)
        s.panH = chitin("chitin_kopf") if FILM else s.pan
        RAUH = alt
        s.dat, s.zahl = {}, 0
        s.wing = None

    def teil(s, name):
        if name.startswith("Fluegel"):
            if s.wing is None:
                s.wing = fluegel_netze(ader_mat())
            return s.wing[0 if name == "FluegelV" else 1]
        if name not in s.dat:
            q = A.teil(name)
            if name == "Fuss" and FILM and name not in SCAN_TEILE:                      # Fuß aus fünf erkennbaren Gliedern: in der Mitte kräftiger, an den Gelenken eingeschnürt, Krallen kleiner
                q = dict(q); v = np.array(q["v"]); z_ = v[:, 2]; f_ = 1.12 - .46 * sum(np.exp(-((z_ - p_ * 13) / .20) ** 2) for p_ in (.46, .63, .76, .86)) - .30 * np.clip((z_ - 13.0) / 1.2, 0, 1); v[:, 0] *= f_; m_ = np.interp(z_, *_mitte(z_, v[:, 1])); v[:, 1] = m_ + (v[:, 1] - m_) * f_; q["v"] = v
            if name == "Geissel" and FILM and name in SCAN_TEILE:      # die gescannte Geißel ist stark gekrümmt getrocknet: lebend trägt die Ameise sie fast gerade (die Hälfte nimmt schon scan.py heraus)
                q = dict(q); v, h_ = np.array(q["v"]), np.array(q["h"]); e_ = np.arange(-.25, 11.5, .5); z_ = v[:, 2]
                mi = np.array([[v[np.abs(z_ - e) < .3][:, k].mean() if (np.abs(z_ - e) < .3).any() else 0 for e in e_] for k in (0, 1)])
                for k in (0, 1):
                    v[:, k] -= .32 * np.interp(z_, e_, mi[k]); h_[..., k] -= .32 * np.interp(h_[:, :1, 2], e_, mi[k])
                q["v"], q["h"] = v, h_
            glied = name in ("Kiefer", "KieferA", "Schenkel", "Schiene", "Fuss", "Schaft", "Geissel")
            ausscan = name in SCAN_TEILE and not FILM           # im Film bleiben die Töne einheitlich mit Brust und Hinterleib der Königin
            rumpf = ausscan and name in ("KopfA", "BrustA", "KopfK")
            w = q["w"] * (1.3 * FLAUM if name == "KopfK" and FILM else .80 if rumpf else HAARDICKE.get(name, .42))
            if name in KAHL and not rumpf:                   # Hinterleib und Brust fast blank: dichter Flaum macht daraus braunen Filz
                w = w * (np.random.default_rng(977).random(len(w)) < np.where(q["w"][:, 0] > KAHL[name], 1, .75 if name in ("Schenkel", "Schiene", "Schaft") else (.45 if SCAN_TEILE and not FILM else .07) if name == "LeibA" else LEIBHAAR if name == "LeibK" else KOPFHAAR if name == "KopfK" else BRUSTHAAR if name == "BrustK" else .22))[:, None]
            if FILM and name in ("LeibK", "BrustK"):         # der feine Flaum aus scan.py bleibt vollständig
                w = np.where(q["w"][:, :1] < .00009, q["w"] * FLAUM, w)
            s.dat[name] = (netz(name, q["v"], q["f"], q["n"], q["c"], [s.panK if name == "Kiefer" else s.panKA if name == "KieferA" else s.echt[glied] if ausscan else s.leib if SCAN_TEILE and not FILM and name in ("LeibA", "Stiel") else s.panL if glied else s.panH if name == "KopfK" else s.pan]), fell(name + "_haar", q["h"], w, s.ha))
        return s.dat[name]

    def setze(s, name, lg, zeiten=None, haar=True):
        """zeiten: Bildnummern zu den Zeilen von lg (None = steht still)"""
        ort, q, g = lg
        o = None
        for i, d in enumerate(s.teil(name)):
            if i == 1 and not haar and not name.startswith("Fluegel"):
                break
            x = bpy.data.objects.new(name, d); s.co.objects.link(x)
            s.zahl += 1
            if o is not None:
                x.parent = o
                continue
            o = x
            o.rotation_mode = "QUATERNION"
            o.location, o.rotation_quaternion, o.scale = ort[0], q[0], g[0]
            if zeiten is not None:
                schluessel(o, zeiten, [("location", ort), ("rotation_quaternion", q)] + ([("scale", g)] if np.ptp(g, axis=0).max() > 1e-5 else []))
        return o


def schluessel(o, zeiten, bahnen):
    """gerade Schlüsselbilder für viele Zeiten auf einmal"""
    ac = bpy.data.actions.new(o.name)
    o.animation_data_create().action = ac
    n = len(zeiten)
    for pfad, w in bahnen:
        w = np.asarray(w, float).reshape(n, -1)
        for i in range(w.shape[1]):
            f = ac.fcurve_ensure_for_datablock(o, pfad, index=i)
            f.keyframe_points.add(n)
            co = np.empty((n, 2), np.float32); co[:, 0] = zeiten; co[:, 1] = w[:, i]
            f.keyframe_points.foreach_set("co", co.ravel())
            f.keyframe_points.foreach_set("interpolation", np.ones(n, np.int32))       # 1 = LINEAR
            f.update()
