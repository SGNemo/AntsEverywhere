# -*- coding: utf-8 -*-
"""Körperteile der Arbeiterin für extreme Nahaufnahmen (Steam-Bilder), nach Makrofotos von Lasius niger neu geformt.
Ersetzt beim Einlesen die Teile in ameise.TEILE; seit dem 24.12. benutzt sie auch der Introfilm (über tier.py). Achsen: x Seite, y Gesicht/oben, z vorne."""
import os

import numpy as np

import ameise as A
from ameise import BEIN, AUGE, BODY, caps, ell, g, prof, rotz, roty, smax, smin, step

M = 1.05                                                       # Größe des Kopfes wie in ameise.kopf("a")
AUGE_M, AUGE_R = np.array([.0352, .0108, -.0095]), np.array([.0050, .0098, .0138])


def auge_dreh(sd):
    return roty(sd * -.12) @ rotz(sd * .42)


def wellig(t, saat, a, n=5):
    """kleine Unregelmäßigkeit entlang eines Glieds"""
    r = np.random.default_rng(saat); return sum(a / (k + 1) ** .7 * np.sin(2 * np.pi * (k + 1) * t * r.uniform(.6, 1.4) + r.uniform(0, 6.3)) for k in range(n))


def kopf():
    """Umriss von vorn wie im Foto: breiteste Stelle an den Augen, fast gerader Hinterrand mit runden Ecken, zum Kiefer schmaler; Gesicht glatt, nur Clypeus und Fühlergruben gezeichnet"""
    s = A.Netz()
    B = [(-.0455, 0), (-.0450, .016), (-.0425, .0265), (-.0375, .0340), (-.0290, .0392), (-.0170, .0418), (-.0040, .0420), (.0090, .0400), (.0210, .0362), (.0310, .0315), (.0385, .0255), (.0435, .0170), (.0465, .0080), (.0475, 0)]
    O = [(-.0455, 0), (-.0430, .0110), (-.0350, .0200), (-.0210, .0262), (-.0040, .0282), (.0110, .0266), (.0240, .0222), (.0350, .0160), (.0430, .0090), (.0475, 0)]
    U = [(-.0455, 0), (-.0430, .0085), (-.0340, .0165), (-.0180, .0215), (.0, .0225), (.018, .0190), (.032, .0135), (.042, .0075), (.0475, 0)]

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]; ax = np.abs(x)
        w = np.maximum(prof(z, B), 6e-4); o = np.maximum(prof(z, O), 5e-4); u = np.maximum(prof(z, U), 5e-4)
        h = np.where(y > 0, o, u); nn = 2.12
        d = (((ax / w) ** nn + (np.abs(y) / h) ** nn) ** (1 / nn) - 1) * np.minimum(w, h) * .9
        d = np.maximum(d, np.maximum(-.0455 - z, z - .0475)); oben = step(.0, .008, y)
        # Clypeus: sanft gewölbtes Schild, feine Naht, Vorderrand als dünne Lippe über den Kiefern
        cl = z - (.0205 + .42 * np.maximum(ax - .004, 0)); rand = .0200 + .10 * (.045 - z)
        innen = step(-.002, .004, cl) * step(rand + .003, rand - .003, ax)
        d = d - oben * innen * (.0011 + .0016 * g(ax, .0105)) + oben * .00065 * g(cl, .0008) * step(rand + .003, rand - .002, ax)
        # Stirnleisten und Fühlergruben, dicht beieinander wie bei Lasius
        d = d - oben * .0016 * g(ax - .0125 - .10 * (.020 - z) + .0012, .0016) * step(.003, .010, z) * step(.0230, .0175, z)
        d = d + oben * .0034 * g(np.sqrt((ax - .0165) ** 2 + ((z - .0165) / 1.15) ** 2), .0040)
        d = d + oben * .00035 * g(ax, .0006) * step(-.010, .002, z) * step(.018, .012, z)
        # Wangen, Kiefergelenk
        d = smin(d, ell(np.stack([ax, y, z], -1), (.0215, -.001, .0345), (.0085, .0095, .0080)), .007)
        d = d + step(0, -.008, y) * .0010 * g(ax, .0010) * step(.02, .0, z) + step(0, -.006, y) * .0030 * g(ax, .010) * g(z - .030, .010)
        # leichte Dellen, damit das Glanzlicht nicht wie poliert läuft
        d = d + .00010 * np.sin(x * 310 + 1.3 + 2 * np.sin(z * 90)) * np.sin(z * 270 + .4 + 2 * np.sin(x * 110)) + .00005 * np.sin(x * 620 + z * 410 + 3 * np.sin(z * 130 - x * 70))
        q = (np.stack([ax, y, z], -1) - AUGE_M) @ auge_dreh(1); au = np.sqrt(((q / AUGE_R)[..., 1:] ** 2).sum(-1))
        return d + .00035 * g(au - 1.05, .06) * step(.022, .030, ax)
    s.feld((-.050, -.030, -.050), (.050, .034, .052), .00062, f)
    for sd in (-1, 1):
        mi = AUGE_M * [sd, 1, 1]; s.feld(mi - .02, mi + .02, .0005, lambda P: ell(P, mi, AUGE_R, auge_dreh(sd)), AUGE)
    t = np.linspace(0, 1, 28)
    for sd in (-1, 1):
        for L, x0, w, r in ((.052, .0085, .5, .00105), (.026, .0040, .25, .0009)):
            C = np.stack([sd * (x0 + .006 * t * w), -.0125 - .010 * np.sin(t * 2.4), .036 - L * t + .006 * np.sin(t * 3)], 1)
            s.rohr(C, r * (.75 + .35 * np.abs(np.sin(t * np.pi * 5)) ** .5) * np.clip((1 - t) * 14, 0, 1) ** .5, 10, BEIN)
    s.fertig(); haut = lambda c: (c[:, 1:].sum(1) < .5) * 1.
    strich = lambda p: np.stack([p[:, 0] * .5, 0 * p[:, 0], -.03 - .0 * p[:, 0]], 1)
    s.haare(15000, .0050, .16, .00021, wo=lambda p, n, c: haut(c) * (1 - .55 * g(p[:, 0], .012) * step(.012, .022, p[:, 2])), wohin=strich, saat=3, streu=.30, biegen=.25)
    s.haare(70, .0095, 1.0, .00036, wo=lambda p, n, c: haut(c) * step(-.024, -.040, p[:, 2]), saat=4, biegen=.5)
    s.haare(26, .0085, .9, .00034, wo=lambda p, n, c: haut(c) * step(.004, .012, p[:, 1]) * step(.020, .028, p[:, 2]), saat=5, richtung=(0, 0, 1), biegen=.4)
    s.haare(46, .0080, .75, .00032, wo=lambda p, n, c: haut(c) * step(.040, .044, p[:, 2]), saat=6, richtung=(0, 0, 1), biegen=-.2)
    s.haare(60, .0065, .9, .00032, wo=lambda p, n, c: haut(c) * step(.028, .034, np.abs(p[:, 0])), saat=7, biegen=.5)
    s.v = s.v * M; s.haar = [(k * M, w) for k, w in s.haar]
    return s


def kopf_koenigin():
    """gleiches Gesicht, etwas kleiner im Verhältnis zum Körper, dazu die drei Punktaugen auf dem Scheitel"""
    s = kopf(); p = A.Netz(); k = .94 / M
    for x, y, z in ((0, .0262, -.0115), (.0078, .0246, -.0205), (-.0078, .0246, -.0205)):
        mi = np.array([x, y, z]) * M; p.feld(mi - .006, mi + .006, .0004, lambda P: ell(P, mi, np.array([.0031, .0027, .0031])), A.OCEL)
    p.fertig(); n = len(s.v)
    s.v, s.n, s.f, s.c = np.concatenate([s.v, p.v]) * k, np.concatenate([s.n, p.n]), np.concatenate([s.f, p.f + n]), np.concatenate([s.c, p.c])
    s.haar = [(h * k, w) for h, w in s.haar]
    return s


def kiefer():
    """Dreieckig und gewölbt, Kaurand mit Spitzenzahn und sechs kleineren Zähnen; Riefen laufen zum Kaurand"""
    s = A.Netz()

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        aussen = .21 - .16 * step(.0, .3, z) * .2 - .74 * np.clip(z - .30, 0, 1) ** 1.9
        k = (z - .42) / .095; phase = np.abs((k % 1) - .5) * 2                    # Zahnspitzen
        zahn = (.085 + .05 * step(.80, .98, z)) * phase ** 1.3 * step(.38, .44, z)
        innen = -.09 - .47 * step(.16, .46, z) + .24 * step(.50, 1.05, z) + zahn
        d = np.maximum(np.maximum(x - aussen, innen - x), np.maximum(-z - .05, z - 1.05))
        mi, ha = (aussen + innen) / 2, np.maximum((aussen - innen) / 2, .03)
        wo = np.sqrt(np.clip(1 - ((x - mi) / (ha * 1.12)) ** 2, .03, 1))
        dick = (.185 - .075 * step(.1, .95, z)) * wo
        rief = .0026 * np.sin((x * .80 + z * .35) * 120 + 2.2 * np.sin(z * 7) + 1.6 * np.sin(x * 23 + z * 17)) * (.5 + .5 * np.sin(x * 31 - z * 13 + 1)) * step(.10, .25, z)
        return smax(d, np.abs(y + .12 * (z - .3) ** 2) - dick + rief * step(-.02, .03, y), .035)
    s.feld((-.68, -.3, -.1), (.35, .3, 1.12), .0065, f, lambda v, n: np.stack([0 * v[:, 0], 0 * v[:, 0], 0 * v[:, 0], 1 - .0 * v[:, 0]], 1))
    s.fertig()
    s.haare(110, .11, .35, .0040, saat=9, richtung=(-.5, 0, 1), wo=lambda p, n, c: step(-.42, -.2, p[:, 0]))
    s.haare(26, .20, .8, .0070, saat=10, richtung=(0, 0, 1), wo=lambda p, n, c: step(-.1, .1, p[:, 0]))
    return s


def _bein(s, t, verh, r, flach, ton, bieg, saat):
    c = np.stack([wellig(t, saat, .045), bieg * np.sin(np.pi * t) + wellig(t, saat + 1, .05), t * verh], 1)
    R = np.stack([r * flach * (1 + wellig(t, saat + 2, .022)), r * (1 + wellig(t, saat + 3, .022))], 1)
    s.rohr(c, R, 40, np.stack([.10 * (ton > .95), 0 * t, 0 * t, ton], 1))


def schenkel():
    s = A.Netz(); t = np.linspace(0, 1, 160); verh = 9.0
    r = prof(t, [(0, .30), (.03, .47), (.10, .66), (.24, 1.02), (.40, 1.06), (.64, .80), (.84, .52), (.93, .46), (.975, .50), (1, .26)])
    _bein(s, t, verh, r, .70, prof(t, [(0, 1), (.06, .85), (.18, .30), (.70, .28), (.86, .62), (.94, 1), (1, 1)]), .30, 60)
    A._knopf(s, (0, 0, verh), .42); s.fertig()
    s.haare(3600, .34, .16, .0135, saat=41, richtung=(0, 0, 1), streu=.28, biegen=.25); s.haare(16, .62, .8, .020, saat=42, richtung=(0, 0, 1))
    return s


def schiene():
    s = A.Netz(); t = np.linspace(0, 1, 160); verh = 9.5
    r = prof(t, [(0, .32), (.03, .46), (.075, .36), (.16, .44), (.34, .58), (.58, .68), (.82, .66), (.94, .58), (1, .34)])
    _bein(s, t, verh, r, .78, prof(t, [(0, 1), (.07, 1), (.20, .50), (.62, .36), (.84, .58), (.95, 1), (1, 1)]), .24, 70)
    for x in (-.18, .22):
        u = np.linspace(0, 1, 12); s.rohr(np.stack([x + .25 * x * u, -.35 - .55 * u, verh * .985 + 1.5 * u], 1), .10 * (1 - u) + .01, 8, BEIN)
    s.fertig()
    s.haare(3600, .36, .22, .0135, saat=43, richtung=(0, 0, 1), streu=.25, biegen=.25); s.haare(34, .60, .7, .021, saat=44, richtung=(0, 0, 1), wo=lambda p, n, c: step(0, -.3, p[:, 1]))
    return s


def fuss():
    s = A.fuss(13.0); s.haare(2200, .34, .30, .0135, saat=52, richtung=(0, 0, 1), streu=.25)
    return s


def schaft():
    s = A.Netz(); t = np.linspace(0, 1, 140); verh = 11.0
    r = prof(t, [(0, .55), (.015, .62), (.035, .50), (.055, .32), (.09, .38), (.30, .50), (.65, .62), (.90, .70), (.97, .62), (1, .3)])
    _bein(s, t, verh, r, .95, prof(t, [(0, .9), (.10, .80), (.5, .62), (.9, .75), (1, 1)]), -.62, 80); s.fertig()
    s.haare(3600, .32, .22, .0135, saat=47, richtung=(0, 0, 1), streu=.28, biegen=.25); s.haare(12, .55, .9, .019, saat=48, richtung=(0, 0, 1))
    return s


def geissel():
    """11 deutlich abgesetzte Glieder, samtig; hängt im Bogen"""
    s = A.Netz(); verh = 11.0
    lg = np.array([1.55, 1.0, .95, .95, .97, 1.0, 1.02, 1.05, 1.08, 1.12, 1.85]); z = np.concatenate([[0], np.cumsum(lg)]) / lg.sum()
    for i in range(11):
        u = np.linspace(0, 1, 26); r0 = .40 + .20 * (i / 10) ** .8
        r = r0 * (prof(u, [(0, .50), (.07, .80), (.35, .95), (.78, 1.0), (.93, .88), (1, .52)]) if i < 10 else prof(u, [(0, .50), (.08, .84), (.40, 1.0), (.70, .88), (.92, .48), (1, .03)]))
        zz = z[i] + (z[i + 1] - z[i]) * u; ton = prof(u, [(0, 1), (.12, .85), (.5, .60), (.88, .70), (1, 1)])
        s.rohr(np.stack([wellig(zz, 90, .05), 1.5 * np.sin(np.pi * zz) + wellig(zz, 91, .04), zz * verh], 1), r, 24, np.stack([0 * u, 0 * u, 0 * u, ton], 1))
    s.fertig(); s.haare(8000, .20, .38, .0115, saat=49, richtung=(0, 0, 1), streu=.3); s.haare(60, .36, .9, .016, saat=50, richtung=(0, 0, 1))
    return s


def rumpf():
    s = A.brust("a"); s.haare(6500, .0050, .15, .00021, wo=lambda p, n, c: (c[:, 3] < .7) * 1., saat=61); return s


A.VERSION = int(os.path.getmtime(os.path.abspath(__file__))) % 10 ** 9      # eigener Zwischenspeicher, unabhängig von den Film-Teilen
A.TEILE.update(KopfA=kopf, KopfK=kopf_koenigin, Kiefer=kiefer, Schenkel=schenkel, Schiene=schiene, Fuss=fuss, Schaft=schaft, Geissel=geissel, BrustA=rumpf)
