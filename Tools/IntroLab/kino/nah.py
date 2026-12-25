# -*- coding: utf-8 -*-
"""Körperteile der Arbeiterin für extreme Nahaufnahmen (Steam-Bilder), nach Makrofotos von Lasius niger neu geformt.
Ersetzt beim Einlesen die Teile in ameise.TEILE; seit dem 24.12. benutzt sie auch der Introfilm (über tier.py). Achsen: x Seite, y Gesicht/oben, z vorne."""
import os
import zlib

import numpy as np

import ameise as A
from ameise import BEIN, AUGE, BODY, caps, ell, g, prof, rotz, roty, smax, smin, step

M = 1.05                                                       # Größe des Kopfes wie in ameise.kopf("a")
AUGE_M, AUGE_R = np.array([.0300, .0108, -.0030]), np.array([.0094, .0116, .0160])         # Kuppel, die Mitte sitzt tief im Kopf: sonst sieht man die scharfe Kante der Linse


def auge_dreh(sd):
    return roty(sd * -.12) @ rotz(sd * .74)


def waben(P, mi, sd, a=.00090, h=.00013):
    """Auge aus Facetten: Ellipsoid mit kleinen Kuppeln im Sechseckgitter, von außen gesehen gleichmäßig"""
    R = auge_dreh(sd); q = (P - mi) @ R; u, v = q[..., 1] / a, q[..., 2] / (a * 3 ** .5)
    d1 = (u - np.round(u)) ** 2 + 3 * (v - np.round(v)) ** 2
    d2 = (u - np.floor(u) - .5) ** 2 + 3 * (v - np.floor(v) - .5) ** 2
    return ell(P, mi, AUGE_R, R) - h * (1 - np.minimum(d1, d2) / .333)


def wellig(t, saat, a, n=5):
    """kleine Unregelmäßigkeit entlang eines Glieds"""
    r = np.random.default_rng(saat); return sum(a / (k + 1) ** .7 * np.sin(2 * np.pi * (k + 1) * t * r.uniform(.6, 1.4) + r.uniform(0, 6.3)) for k in range(n))


_WELLEN = [(np.random.default_rng(700 + i).normal(0, 1, 3), 2 * np.pi / w, np.random.default_rng(800 + i).uniform(0, 6.3)) for i, w in enumerate(np.geomspace(.006, .026, 14))]


def feldrauschen(P, ab=0, bis=14):
    """weiches räumliches Rauschen (etwa -1..1) für flache Dellen, Haarwirbel und kahle Flecken"""
    s = 0
    for v, k, ph in _WELLEN[ab:bis]:
        v = v / np.linalg.norm(v); s = s + np.sin(k * (P[..., 0] * v[0] + P[..., 1] * v[1] + P[..., 2] * v[2]) + ph)
    return s / np.sqrt((bis - ab) / 2) / 1.6


def kopf():
    """Umriss von vorn wie im Foto: breiteste Stelle an den Augen, fast gerader Hinterrand mit runden Ecken, zum Kiefer schmaler; Gesicht glatt, nur Clypeus und Fühlergruben gezeichnet"""
    s = A.Netz()
    B = [(-.0455, 0), (-.0450, .016), (-.0425, .0265), (-.0375, .0340), (-.0290, .0392), (-.0170, .0418), (-.0040, .0420), (.0090, .0400), (.0210, .0362), (.0310, .0300), (.0385, .0236), (.0435, .0155), (.0465, .0080), (.0475, 0)]
    O = [(-.0455, 0), (-.0430, .0110), (-.0350, .0200), (-.0210, .0262), (-.0040, .0282), (.0110, .0266), (.0240, .0222), (.0350, .0160), (.0430, .0090), (.0475, 0)]
    U = [(-.0455, 0), (-.0430, .0085), (-.0340, .0165), (-.0180, .0215), (.0, .0225), (.018, .0190), (.032, .0135), (.042, .0075), (.0475, 0)]

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]; ax = np.abs(x)
        w = np.maximum(prof(z, B), 6e-4); o = np.maximum(prof(z, O), 5e-4); u = np.maximum(prof(z, U), 5e-4)
        h = np.where(y > 0, o, u); nn = 2.12
        d = (((ax / w) ** nn + (np.abs(y) / h) ** nn) ** (1 / nn) - 1) * np.minimum(w, h) * .9
        d = np.maximum(d, np.maximum(-.0455 - z, z - .0480 + 7.5 * np.maximum(ax - .004, 0) ** 2)); oben = step(.0, .008, y)
        # Clypeus: sanft gewölbtes Schild, feine Naht, Vorderrand als dünne Lippe über den Kiefern
        cl = z - (.0205 + .42 * np.maximum(ax - .004, 0)); rand = .0200 + .10 * (.045 - z)
        innen = step(-.008, .018, cl) * step(rand + .003, rand - .003, ax)
        d = d - oben * innen * (.0002 + .0046 * g(ax, .0135) * step(.013, .033, z) + .00015 * g(ax, .0045)) + oben * .00027 * g(cl, .0015) * step(rand + .003, rand - .002, ax)
        # Stirnleisten und Fühlergruben, dicht beieinander wie bei Lasius
        d = d - oben * .0005 * g(ax - .0125 - .10 * (.020 - z) + .0012, .0026) * step(.003, .010, z) * step(.0230, .0175, z)
        d = d + oben * .0017 * g(np.sqrt((ax - .0165) ** 2 + ((z - .0165) / 1.15) ** 2), .0066)
        d = d + oben * .00005 * np.clip(.7 + .9 * feldrauschen(P, 0, 7), 0, 1.6) * g(ax + .0005 * feldrauschen(P, 3, 10), .0010) * step(-.010, .002, z) * step(.018, .012, z)
        # Wangen, Kiefergelenk
        d = smin(d, ell(np.stack([ax, y, z], -1), (.0215, -.001, .0345), (.0085, .0095, .0080)), .007)
        d = d + step(0, -.008, y) * .0010 * g(ax, .0010) * step(.02, .0, z) + step(0, -.006, y) * .0030 * g(ax, .010) * g(z - .030, .010)
        q = (np.stack([ax, y, z], -1) - AUGE_M) @ auge_dreh(1); au = np.sqrt(((q / AUGE_R)[..., 1:] ** 2).sum(-1))
        d = smin(d, ell(np.stack([ax, y, z], -1), (0, -.0055, .0470), (.0175, .0050, .0125)), .004)          # Mundteile hinter den Kiefern: kein Loch, durch das man den Wald sieht
        d = d + .000040 * feldrauschen(P)          # echter Panzer ist nie glatt wie eine Kugel: flache Dellen
        e = q / (AUGE_R - .0014); en = np.sqrt((e ** 2).sum(-1)); d = smin(d, (en - 1) * AUGE_R.min(), .0016)          # der Panzer läuft weich an die Augenkuppel heran, keine Schnittkante
        return d
    s.feld((-.050, -.030, -.050), (.050, .034, .0625), .00062, f)          # Kasten bis hinter die Mundteile, sonst schneidet er sie als eckiges Plättchen ab
    for sd in (-1, 1):
        mi = AUGE_M * [sd, 1, 1]; s.feld(mi - .0185, mi + .0185, .00021, lambda P: waben(P, mi, sd), AUGE)
    t = np.linspace(0, 1, 28)
    for sd in (-1, 1):
        for L, x0, w, r in ((.052, .0085, .5, .00105), (.026, .0040, .25, .0009)):
            C = np.stack([sd * (x0 + .006 * t * w), -.0125 - .010 * np.sin(t * 2.4), .036 - L * t + .006 * np.sin(t * 3)], 1)
            s.rohr(C, r * (.75 + .35 * np.abs(np.sin(t * np.pi * 5)) ** .5) * np.clip((1 - t) * 14, 0, 1) ** .5, 10, BEIN)
    s.fertig(); haut = lambda c: (c[:, 1:].sum(1) < .5) * 1.
    augen = np.flatnonzero(s.c[:, 1] > .5); rand = step(.0000, .0004, f(s.v[augen]))          # Augenrand: Farbe und Glanz gehen weich in den Panzer über
    strich = lambda p: np.stack([p[:, 0] * .5, 0 * p[:, 0], -.03 - .0 * p[:, 0]], 1)
    # Flaum wie im Makrofoto: wellig, in Büscheln, mit dünnen Stellen, verschieden lang und dick
    def wirbel(p):
        w = .42 * feldrauschen(p, 3, 10) + .22 * feldrauschen(p * 2.3 + .01, 0, 5); d = strich(p); return np.stack([d[:, 0] * np.cos(w) - d[:, 2] * np.sin(w), d[:, 1], d[:, 0] * np.sin(w) + d[:, 2] * np.cos(w)], 1)
    def dicht(p, a, sch):
        return np.clip(.5 + sch * (feldrauschen(p * 1.7 + a, 0, 7)), .04, 1) * (1 - .6 * g(p[:, 0], .013) * step(.0, .012, p[:, 2]))
    for i, (z, l, he, di, st, bi, sch) in enumerate(((40000, .0019, .11, .000072, .20, .20, .35), (18000, .0026, .13, .000085, .20, -.20, .55), (3000, .0034, .20, .000100, .26, .40, .8), (160, .0062, .45, .000130, .30, .50, .8))):
        s.haare(z, l, he, di, wo=lambda p, n, c: haut(c) * dicht(p, .013 * i, sch), wohin=wirbel, saat=3 + 40 * i, streu=st, biegen=bi)
    s.haare(44, .0135, .95, .00025, wo=lambda p, n, c: haut(c) * step(-.024, -.040, p[:, 2]), saat=4, biegen=.5)
    s.haare(26, .0085, .60, .00018, wo=lambda p, n, c: haut(c) * step(.002, .008, p[:, 1]) * step(.004, .028, p[:, 2]), saat=5, richtung=(0, 0, 1), biegen=.4)
    s.haare(14, .0090, .40, .00028, wo=lambda p, n, c: haut(c) * step(.040, .044, p[:, 2]), saat=6, richtung=(0, 0, 1), biegen=.12)
    s.haare(60, .0065, .9, .00032, wo=lambda p, n, c: haut(c) * step(.028, .034, np.abs(p[:, 0])), saat=7, biegen=.5)
    s.c = s.c.copy(); s.c[augen, 1] = np.maximum(rand, .02)
    s.c[:, 0] = np.maximum(s.c[:, 0], haut(s.c) * step(.041, .050, s.v[:, 2] + .25 * np.abs(s.v[:, 0])))      # zum Mund hin rotbraun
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
    s.c = s.c.copy(); s.c[:, 0] *= .22                                          # der Film färbt helle Ränder kräftig: am Kopf wäre das eine beige Schnauze
    def form(p):
        """von oben gesehen hinten breit mit Ecken und eingebuchtetem Hinterrand, nach vorn schmaler: keine Kugel"""
        for sd in (-1, 1):                                                     # Augen größer; der Panzer ringsum wölbt sich mit, darum keine Kante
            q = p - AUGE_M * [sd, 1, 1] * M * k; p = p + q * (.09 * step(.0330, .0100, np.linalg.norm(q, axis=-1)))[..., None]
        x, y, z = p[..., 0], p[..., 1], p[..., 2]; hi = step(-.006, -.034, z)
        return np.stack([x * (1 + .135 * hi - .07 * step(.012, .038, z)), y * (1 - .06 * hi), z + hi * (.0030 * np.clip(1 - (x / .030) ** 2, 0, 1) - .0030 * g(np.abs(x) - .030, .013))], -1)
    e = 2e-4; J = np.stack([(form(s.v + np.eye(3)[i] * e) - form(s.v - np.eye(3)[i] * e)) / (2 * e) for i in range(3)], -1)
    n = np.einsum("nij,nj->ni", np.linalg.inv(J).transpose(0, 2, 1), s.n); s.n = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)
    s.v = form(s.v); s.haar = [(form(h).astype(np.float32), w) for h, w in s.haar]
    return s


def kiefer():
    """Dreieckig und gewölbt, Kaurand mit Spitzenzahn und sechs kleineren Zähnen; Riefen laufen zum Kaurand"""
    s = A.Netz()

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        aussen = .19 - .055 * step(.05, .40, z) - .92 * np.clip(z - .46, 0, 1) ** 1.9 - .17 * step(.86, 1.06, z)
        k = (z - .42) / .095; phase = np.abs((k % 1) - .5) * 2                    # Zahnspitzen
        zahn = (.105 + .10 * step(.80, .98, z)) * phase ** 1.1 * (.72 + .28 * np.sin(np.floor(k) * 2.4 + 1)) * step(.38, .44, z) * (1 - step(.85, .93, z))          # vorn ein durchgehender Spitzenzahn, sonst löst sich seine Spitze als Klümpchen ab
        innen = -.09 - .47 * step(.16, .46, z) + .24 * step(.50, 1.05, z); glatt = innen; innen = innen + zahn          # Dicke aus der glatten Kante, sonst laufen die Zähne als Wellen über den ganzen Kiefer
        d = np.maximum(np.maximum(x - aussen, innen - x), np.maximum(-z - .05, z - 1.05))
        mi, ha = (aussen + glatt) / 2, np.maximum((aussen - glatt) / 2, .03)
        wo = np.sqrt(np.clip(1 - ((x - mi) / (ha * 1.12)) ** 2, .03, 1))
        dick = (.165 - .070 * step(.1, .95, z)) * wo
        rief = .0007 * np.sin((x * .80 + z * .35) * 88 + 2.2 * np.sin(z * 7) + 1.6 * np.sin(x * 23 + z * 17)) * (.5 + .5 * np.sin(x * 31 - z * 13 + 1)) * step(.10, .25, z)
        return smax(d, np.abs(y + .12 * (z - .3) ** 2) - dick + rief * step(-.02, .03, y), .016)
    s.feld((-.68, -.3, -.1), (.35, .3, 1.12), .0065, f, lambda v, n: np.stack([0 * v[:, 0], 0 * v[:, 0], 0 * v[:, 0], 1 - .0 * v[:, 0]], 1))
    s.fertig()
    s.haare(170, .10, .35, .0022, saat=9, richtung=(-.5, 0, 1), wo=lambda p, n, c: step(-.42, -.2, p[:, 0]) * (.35 + .65 * step(.0, .15, p[:, 0])))
    s.haare(34, .24, .8, .0080, saat=10, richtung=(0, 0, 1), wo=lambda p, n, c: step(-.1, .1, p[:, 0]))
    return s


def _bein(s, t, verh, r, flach, ton, bieg, saat):
    c = np.stack([wellig(t, saat, .025), bieg * np.sin(np.pi * t) + wellig(t, saat + 1, .03), t * verh], 1)
    R = np.stack([r * flach * (1 + wellig(t, saat + 2, .008)), r * (1 + wellig(t, saat + 3, .008))], 1)
    s.rohr(c, R, 96, np.stack([.10 * (ton > .95), 0 * t, 0 * t, ton], 1))


def schenkel():
    s = A.Netz(); t = np.linspace(0, 1, 160); verh = 9.0
    r = prof(t, [(0, .30), (.03, .47), (.10, .66), (.24, 1.02), (.40, 1.06), (.64, .80), (.84, .52), (.93, .46), (.975, .50), (1, .26)])
    _bein(s, t, verh, r, .86, prof(t, [(0, 1), (.06, .85), (.18, .30), (.70, .28), (.86, .62), (.94, 1), (1, 1)]), .30, 60)
    A._knopf(s, (0, 0, verh), .42); s.fertig()
    s.haare(3000, .34, .38, .0145, saat=41, richtung=(0, 0, 1), streu=.45, biegen=.25); s.haare(70, .62, .8, .026, saat=42, richtung=(0, 0, 1))
    return s


def schiene():
    s = A.Netz(); t = np.linspace(0, 1, 160); verh = 9.5
    r = prof(t, [(0, .32), (.03, .46), (.075, .29), (.16, .33), (.34, .44), (.58, .60), (.80, .66), (.92, .58), (.975, .42), (1, .16)])
    _bein(s, t, verh, r, .94, prof(t, [(0, 1), (.07, 1), (.20, .50), (.62, .36), (.84, .58), (.95, 1), (1, 1)]), .36, 70)
    A._knopf(s, (0, 0, verh), .27)                            # Gelenkhaut zum Fuß statt abgesägtem Rohr
    for x in (.20,):
        u = np.linspace(0, 1, 12); s.rohr(np.stack([.06 + .12 * u, -.16 - .62 * u, verh * .955 + 1.5 * u], 1), .065 * (1 - u) + .008, 8, BEIN)
    s.fertig()
    s.haare(3200, .34, .42, .0145, saat=43, richtung=(0, 0, 1), streu=.45, biegen=.25, wo=lambda p, n, c: step(verh * .985, verh * .96, p[:, 2])); s.haare(80, .62, .7, .026, saat=44, richtung=(0, 0, 1), wo=lambda p, n, c: step(0, -.3, p[:, 1]))
    return s


def fuss():
    s = A.fuss(13.0); s.v[:, :2] *= .80; k = A.Netz(); u = np.linspace(0, 1, 18)
    for sd in (-1, 1):                                        # kräftige, gebogene Krallen, die sich festhaken
        k.rohr(np.stack([sd * (.12 + 1.75 * np.sin(u * 1.5)), .35 * np.sin(u * 3) - 1.2 * u ** 2, 12.9 + 3.6 * u - .7 * u ** 2], 1), .42 * (1 - u) ** .6 + .02, 10, (0, 0, 0, .80))
    k.fertig(); n = len(s.v); s.v, s.n, s.f, s.c = np.concatenate([s.v, k.v]), np.concatenate([s.n, k.n]), np.concatenate([s.f, k.f + n]), np.concatenate([s.c, k.c]); s.haar = [(h * [.80, .80, 1], w) for h, w in s.haar]
    def bieg(v):                                              # die letzten Glieder legen sich flach auf, der Fuß sticht nicht in den Boden
        t = np.clip((v[..., 2] / 13 - .50) / .50, 0, 1.2); v[..., 1] += 1.9 * t ** 2; v[..., 2] -= .6 * t ** 2
        return v
    bieg(s.v); s.haar = [(bieg(h.copy()), w) for h, w in s.haar]; s.haare(1100, .42, .50, .0200, saat=52, richtung=(0, 0, 1), streu=.25)
    return s


def schaft():
    s = A.Netz(); t = np.linspace(0, 1, 140); verh = 11.0
    r = prof(t, [(0, .60), (.015, .66), (.035, .50), (.055, .27), (.09, .32), (.30, .43), (.65, .54), (.90, .62), (.97, .56), (1, .3)])
    _bein(s, t, verh, r, .95, prof(t, [(0, .9), (.10, .80), (.5, .62), (.9, .75), (1, 1)]), -.62, 80); s.fertig()
    s.haare(5200, .25, .50, .0170, saat=47, richtung=(0, 0, 1), streu=.45, biegen=.25); s.haare(150, .85, 1.0, .026, saat=48, richtung=(0, 0, 1))
    return s


def geissel():
    """11 deutlich abgesetzte Glieder, samtig; hängt im Bogen"""
    s = A.Netz(); verh = 11.0
    lg = np.array([1.55, 1.0, .95, .95, .97, 1.0, 1.02, 1.05, 1.08, 1.12, 1.85]); z = np.concatenate([[0], np.cumsum(lg)]) / lg.sum()
    for i in range(11):
        u = np.linspace(0, 1, 26); r0 = .37 + .16 * (i / 10) ** .8
        r = r0 * (prof(u, [(0, .54), (.07, .76), (.30, .95), (.72, 1.0), (.92, .82), (1, .50)]) if i < 10 else prof(u, [(0, .44), (.08, .80), (.35, 1.0), (.70, .95), (.88, .72), (.96, .45), (1, .03)]))
        zz = z[i] + (z[i + 1] - z[i]) * u; ton = prof(u, [(0, 1), (.12, .85), (.5, .60), (.88, .70), (1, 1)])
        s.rohr(np.stack([wellig(zz, 90, .05), 2.3 * np.sin(np.pi * zz) + wellig(zz, 91, .04), zz * verh], 1), r, 24, np.stack([0 * u, 0 * u, 0 * u, ton], 1))
    s.fertig(); s.haare(9000, .15, .65, .0150, saat=49, richtung=(0, 0, 1), streu=.3); s.haare(60, .36, .9, .016, saat=50, richtung=(0, 0, 1))
    return s


def rumpf():
    s = A.brust("a"); s.haare(6500, .0050, .15, .00021, wo=lambda p, n, c: (c[:, 3] < .7) * 1., saat=61); return s


A.VERSION = int(os.path.getmtime(os.path.abspath(__file__))) % 10 ** 9      # eigener Zwischenspeicher, unabhängig von den Film-Teilen
A.TEILE.update(KopfA=kopf, KopfK=kopf_koenigin, Kiefer=kiefer, Schenkel=schenkel, Schiene=schiene, Fuss=fuss, Schaft=schaft, Geissel=geissel, BrustA=rumpf)
import scan  # noqa: E402  Teile aus dem echten Scan ersetzen die von Hand geformten (AE_SCAN=0 schaltet sie ab)
if scan.AN:
    A.VERSION = (A.VERSION + int(os.path.getmtime(scan.__file__)) + sum(int(os.path.getmtime(os.path.join(scan.ORDNER, d))) for d in os.listdir(scan.ORDNER)) + zlib.crc32(os.environ.get("AE_SCAN_OHNE", "").encode())) % 10 ** 9
