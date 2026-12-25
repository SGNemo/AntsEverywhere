# -*- coding: utf-8 -*-
"""Körperteile der Arbeiterin aus einem echten Mikro-CT-Scan (scan/*.npz, Quelle und Pflicht-Namensnennung: scan/QUELLE.md).
Form vom Tier, Ton der Glieder, Augenmaske und Härchen kommen dazu. Der Kopf enthält die geschlossenen Kiefer und die Taster.
AE_SCAN=0 schaltet auf die von Hand geformten Teile aus nah.py zurück."""
import os

import numpy as np

import ameise as A
from ameise import g, prof, step

ORDNER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "scan")
AN = os.environ.get("AE_SCAN", "1") != "0" and os.path.exists(os.path.join(ORDNER, "KopfA.npz"))


def lies(name):
    q = np.load(os.path.join(ORDNER, name + ".npz")); s = A.Netz()
    n = q["n"] / 32000.; n = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-9)
    return s, q, q["v"], n, q["f"]


def kopf():
    import nah
    s, q, v, n, f = lies("KopfA"); aug = q["g"] / 255.; c = np.zeros((len(v), 4), np.float32); c[:, 1] = aug
    x, y, z = v.T; ax = np.abs(x)
    mund = step(.044, .056, z + .10 * ax) * step(-.030, -.020, y)
    taster = step(-.030, -.036, y) * step(-.030, -.010, z)
    c[:, 0] = .75 * mund * (1 - aug); c[:, 3] = .75 * taster
    s.add(v, n, f, c); s.fertig()
    haut = lambda c: (c[:, 1] < .05) * (c[:, 3] < .3) * 1.
    ober = lambda n, y: step(-.55, .1, n[:, 1])
    vorn = lambda p: 1 - .85 * step(.040, .050, p[:, 2])                     # Kiefer fast kahl

    def strich(p):
        w = .42 * nah.feldrauschen(p, 3, 10) + .22 * nah.feldrauschen(p * 2.3 + .01, 0, 5); d = np.stack([p[:, 0] * .5, 0 * p[:, 0], 0 * p[:, 0] - .03], 1)
        return np.stack([d[:, 0] * np.cos(w) - d[:, 2] * np.sin(w), d[:, 1], d[:, 0] * np.sin(w) + d[:, 2] * np.cos(w)], 1)

    def dicht(p, a, sch):
        return np.clip(.5 + sch * nah.feldrauschen(p * 1.7 + a, 0, 7), .04, 1) * (1 - .6 * g(p[:, 0], .010) * step(.0, .012, p[:, 2]))
    for i, (zahl, l, he, di, st, bi, sch) in enumerate(((9000, .0016, .10, .000060, .20, .20, .45), (3600, .0022, .12, .000070, .20, -.20, .55), (700, .0030, .18, .000085, .26, .40, .8), (90, .0056, .45, .000125, .30, .50, .8))):
        s.haare(zahl, l, he, di, wo=lambda p, n, c: haut(c) * ober(n, p) * vorn(p) * dicht(p, .013 * i, sch), wohin=strich, saat=3 + 40 * i, streu=st, biegen=bi)
    s.haare(60, .0095, .95, .00021, wo=lambda p, n, c: haut(c) * step(-.024, -.040, p[:, 2]) * step(0, .3, n[:, 1]), saat=4, biegen=.5)
    s.haare(46, .0070, .75, .00018, wo=lambda p, n, c: haut(c) * step(.3, .6, n[:, 1]) * step(.004, .028, p[:, 2]) * vorn(p), saat=5, richtung=(0, 0, 1), biegen=.4)
    s.haare(70, .0050, .35, .00016, wo=lambda p, n, c: haut(c) * step(.044, .052, p[:, 2]) * step(-.2, .3, n[:, 1]), saat=6, richtung=(0, 0, 1), biegen=.3)
    s.haare(110, .0045, .8, .00018, wo=lambda p, n, c: haut(c) * step(.028, .038, np.abs(p[:, 0])), saat=7, biegen=.5)
    return s


KM = np.array([.945, .90, .90])                                              # Königin: Maße des Kopfs, tier.py streckt danach noch auf KOPF


def koenigin_form(p):
    """Aus dem Arbeiterinnenkopf wird ein Königinnenkopf: Augen größer (der Panzer ringsum geht mit), hinten breiter mit Ecken, flacher Scheitel"""
    p = np.asarray(p, float)
    for sd in (-1, 1):
        q = p - np.array([sd * .0395, .0060, -.0095]); p = p + q * np.array([.06, .27, .27]) * step(.0300, .0080, np.linalg.norm(q, axis=-1))[..., None]
    x, y, z = p[..., 0], p[..., 1], p[..., 2]; hi = step(.000, -.034, z)
    return np.stack([x * (1 + .10 * hi), y * (1 - .06 * hi * (y > 0)), z + hi * .0030 * np.clip(1 - (x / .030) ** 2, 0, 1)], -1) * KM


def kopf_koenigin():
    """Kein Scan einer Königin verfügbar: echter Kopf der Arbeiterin, auf ihre Verhältnisse umgeformt, dazu drei Punktaugen"""
    from nah import ell
    s = kopf(); p = A.Netz()
    for x, z in ((0, -.0100), (.0080, -.0195), (-.0080, -.0195)):
        d = np.hypot(s.v[:, 0] - x, s.v[:, 2] - z); y = s.v[(d < .0012) & (s.v[:, 1] > 0), 1].max(); mi = np.array([x, y - .0007, z])
        p.feld(mi - .005, mi + .005, .0002, lambda P: ell(P, mi, np.array([.0025, .0019, .0025])), A.OCEL)
    p.fertig(); n = len(s.v)
    s.f = s.f[~((s.v[s.f, 1] < -.0405).any(1) & (s.v[s.f, 2] > -.010).all(1))]              # die langen Taster hängen im Film als blitzender Draht unter dem Kopf: nur ihr Ansatz bleibt
    v, nn = np.concatenate([s.v, p.v]), np.concatenate([s.n, p.n]); s.f = np.concatenate([s.f, p.f + n]); s.c = np.concatenate([s.c, p.c])
    e = 2e-4; J = np.stack([(koenigin_form(v + np.eye(3)[i] * e) - koenigin_form(v - np.eye(3)[i] * e)) / (2 * e) for i in range(3)], -1)
    nn = np.einsum("nij,nj->ni", np.linalg.inv(J).transpose(0, 2, 1), nn); s.n = (nn / (np.linalg.norm(nn, axis=1, keepdims=True) + 1e-12)).astype(np.float32)
    s.v = koenigin_form(v).astype(np.float32); s.haar = [(koenigin_form(h).astype(np.float32), w) for h, w in s.haar]
    return s


def glied(name, ton, haare):
    def bau():
        s, q, v, n, f = lies(name); lang = dict(Schenkel=9., Schiene=9.5, Fuss=13., Schaft=11., Geissel=11.)[name]
        t = np.clip(v[:, 2] / lang, 0, 1); a = ton(t); s.add(v, n, f, np.stack([.10 * (a > .95), 0 * t, 0 * t, a], 1)); 
        if name == "Fuss":                                    # der Scan endet vor den Krallen (Rand des Röhrchens): Krallen aus nah.py
            u = np.linspace(0, 1, 18); e = v[v[:, 2] > 12.6].mean(0)
            for sd in (-1, 1):
                s.rohr(np.stack([e[0] + sd * (.12 + 1.5 * np.sin(u * 1.5)), e[1] + .3 * np.sin(u * 3) - 1.0 * u ** 2, 13.0 + 2.6 * u - .5 * u ** 2], 1), .30 * (1 - u) ** .6 + .02, 10, (0, 0, 0, .80))
        r = dict(Schenkel=(.40, .44), Schiene=(.40, .20), Fuss=(.22, 0), Schaft=(.52, .40), Geissel=(.32, 0))[name]      # Gelenkköpfe: schließen die offenen Enden
        for z, r_ in zip((0, lang), r):
            if r_:
                nah_ = v[np.abs(v[:, 2] - z) < .25]; A._knopf(s, (*nah_[:, :2].mean(0), z), r_)
        s.fertig()
        for i, (zahl, l, he, di, st) in enumerate(haare):
            s.haare(zahl, l, he, di, saat=41 + i + 10 * len(name), richtung=(0, 0, 1), streu=st, biegen=.25)
        return s
    return bau


def brust():
    """Brust mit den sechs Hüften, die Beine setzen an deren Spitzen an"""
    s, q, v, n, f = lies("BrustA"); s.add(v, n, f, (0, 0, 0, 0)); s.fertig()
    s.haare(4200, .0026, .18, .000075, wo=lambda p, n, c: step(-.5, .2, n[:, 1]), saat=61, streu=.4)
    s.haare(70, .0125, 1.0, .00026, wo=lambda p, n, c: step(.5, .8, n[:, 1]), saat=62, biegen=.4)
    s.haare(260, .0045, .30, .00012, wo=lambda p, n, c: step(-.5, .1, n[:, 1]), saat=63, streu=.4)
    return s


TEILE = dict(
    KopfA=kopf, KopfK=kopf_koenigin, BrustA=brust,
    Schenkel=glied("Schenkel", lambda t: prof(t, [(0, .8), (.06, .70), (.18, .30), (.70, .28), (.86, .55), (.94, .9), (1, 1)]), ((2600, .34, .34, .0125, .40), (60, .62, .8, .024, .3))),
    Schiene=glied("Schiene", lambda t: prof(t, [(0, 1), (.07, .9), (.20, .50), (.62, .36), (.84, .52), (.95, .9), (1, 1)]), ((2800, .34, .38, .0125, .40), (70, .62, .7, .024, .3))),
    Fuss=glied("Fuss", lambda t: prof(t, [(0, 1), (.1, .85), (1, .9)]), ((1500, .50, .50, .0170, .25),)),
    Schaft=glied("Schaft", lambda t: prof(t, [(0, .9), (.10, .80), (.5, .62), (.9, .75), (1, 1)]), ((4600, .25, .45, .0145, .40), (110, .80, .95, .024, .3))),
    Geissel=glied("Geissel", lambda t: .60 + .28 * np.abs(np.sin(np.pi * 11 * t ** .95)) ** 6, ((8500, .15, .60, .0135, .30), (50, .34, .9, .015, .3))))

if AN:
    FUEHLER = np.array(((.0204, .0212, .0125), (-.0195, .0236, .0100)))       # knapp über dem Boden der beiden Fühlergruben (Mitte der tiefsten Punkte im Scan), dort sitzt das Kugelgelenk
    HUEFTEN = (((.0345, -.0281, -.0098), (.0364, -.0077, -.0368), (.0335, .0100, -.0569)), ((-.0442, .0013, .0055), (-.0188, -.0284, -.0179), (-.0252, .0033, -.0690)))      # rechts, links; vorn, Mitte, hinten
    LANG = {k: float(np.load(os.path.join(ORDNER, k + ".npz"))["lang"]) for k in ("Schaft", "Geissel")}
    A.TEILE.update(TEILE)
    import tier
    tier.SCAN_TEILE = tuple(TEILE)
