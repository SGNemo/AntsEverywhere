# -*- coding: utf-8 -*-
"""Körperteile der Arbeiterin aus einem echten Mikro-CT-Scan (scan/*.npz, Quelle und Pflicht-Namensnennung: scan/QUELLE.md).
Form vom Tier, Ton der Glieder, Augenmaske und Härchen kommen dazu. Der Kopf ist gesäubert (Tools/AntForm/scan/kopfputz.py), die beweglichen Kiefer hat kieferteil.py aus demselben Scan gelöst.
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


def kruemel(s, v, n, wo, zahl, saat, gr=(.00022, .00085)):
    """winzige Erdkrümel, die am Tier haften: eckige Körnchen, auf echten Makrofotos fast immer da"""
    r = np.random.default_rng(saat); w = np.clip(wo, 0, None); t = (1 + 5 ** .5) / 2
    e = np.array([(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]) / 1.9
    f = np.array([(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)])
    for i in r.choice(len(v), zahl, p=w / w.sum()):
        R = np.linalg.qr(r.normal(size=(3, 3)))[0]; a = gr[0] * (gr[1] / gr[0]) ** (r.random() ** 2.2)
        k = (e * r.uniform(.45, 1.35, (12, 1)) * r.uniform(.45, 1.35, 3)) @ R * a + v[i] + n[i] * a * .55
        f_ = f if np.linalg.det(R) > 0 else f[:, ::-1]; d = k[f_].reshape(-1, 3); q = np.cross(d[1::3] - d[::3], d[2::3] - d[::3]); q /= np.linalg.norm(q, axis=1, keepdims=True)
        s.add(d, np.repeat(q, 3, 0), np.arange(60).reshape(-1, 3), (0, 0, 0, 1))      # jede Fläche für sich: eckig statt Kügelchen


def gruben_glatt(v, n, f, orte, r=.0100, mal=60):
    """Rand der Fühlergruben weich ziehen: im Scan ist er kantig ausgebrochen und fing einen harten Glanzstreifen"""
    import scipy.sparse as sp
    d = np.min([np.linalg.norm(v - p, axis=1) for p in orte], 0); w = step(r, r * .55, d)[:, None]; k = np.unique(np.round(v, 6), axis=0, return_inverse=True)[1].ravel(); N = k.max() + 1
    kv = np.zeros((N, 3)); kv[k] = v; kw = np.zeros((N, 1)); kw[k] = w; e = k[np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])]
    M = sp.coo_matrix((np.ones(2 * len(e)), (np.concatenate([e[:, 0], e[:, 1]]), np.concatenate([e[:, 1], e[:, 0]]))), (N, N)).tocsr(); M.data[:] = 1; g_ = np.asarray(M.sum(1)) + 1e-9
    for _ in range(mal):
        kv += (M @ kv / g_ - kv) * kw * .8
    v2 = kv[k]; q = np.cross(kv[k[f[:, 1]]] - kv[k[f[:, 0]]], kv[k[f[:, 2]]] - kv[k[f[:, 0]]]); m = np.zeros((N, 3))
    for i in range(3):
        np.add.at(m, k[f[:, i]], q)
    m = (m / (np.linalg.norm(m, axis=1, keepdims=True) + 1e-12))[k]; m *= np.sign((m * n).sum(1, keepdims=True).sum() or 1); n2 = n * (1 - w) + m * w
    return v2.astype(v.dtype), (n2 / (np.linalg.norm(n2, axis=1, keepdims=True) + 1e-9)).astype(n.dtype)


def kopf():
    import nah
    s, q, v, n, f = lies("KopfA"); aug = q["g"] / 255.; c = np.zeros((len(v), 4), np.float32); c[:, 1] = aug
    v, n = gruben_glatt(v, n, f, q["fuehler"])
    x, y, z = v.T; ax = np.abs(x)
    c[:, 0] = .62 * step(.032, .050, z + .25 * ax) * (1 - aug)                # zum Mund hin rotbraun
    c[:, 0] += q["linse"] / 255. * (aug > .02)                                 # im Auge: Raster der Linsen
    for p in q["fuehler"]:                                                    # Fühlergruben: matte Gelenkhaut statt blankem Panzer
        d = np.linalg.norm(v - p, axis=1); c[:, 2] = np.maximum(c[:, 2], np.maximum(.8 * step(.0052, .0026, d), .26 * step(.0130, .0070, d)) * (1 - aug))
    c[:, 2] = np.maximum(c[:, 2], .45 * ((ax < .0180) & (z > .0470) & (y < .0040)))      # Polster hinter den Kiefern: dunkel und matt
    s.add(v, n, f, c); kruemel(s, v, n, (aug < .05) * step(-.3, .3, n[:, 1]) * (.25 + step(.45, .65, nah.feldrauschen(v * 1.3, 0, 9) * .5 + .5)), 90, 88); s.fertig()
    haut = lambda c: (c[:, 1] < .05) * (c[:, 2] < .3) * (c[:, 3] < .5) * 1.
    frei = lambda p: step(.0145, .0200, np.min([np.linalg.norm(p - m, axis=1) for m in q["auge"]], 0))      # lange Borsten nicht quer vor den Augen
    ober = lambda n, y: step(-.55, .1, n[:, 1])

    def strich(p):
        w = .20 * nah.feldrauschen(p, 3, 10) + .16 * nah.feldrauschen(p * 2.3 + .01, 0, 5); d = np.stack([p[:, 0] * .5, 0 * p[:, 0], 0 * p[:, 0] - .03], 1)
        return np.stack([d[:, 0] * np.cos(w) - d[:, 2] * np.sin(w), d[:, 1], d[:, 0] * np.sin(w) + d[:, 2] * np.cos(w)], 1)

    def dicht(p, a, sch):
        return np.clip(.5 + sch * nah.feldrauschen(p * 1.7 + a, 0, 7), .04, 1) * (1 - .35 * g(p[:, 0], .007) * step(.0, .012, p[:, 2]))
    for i, (zahl, l, he, di, st, bi, sch) in enumerate(((42000, .0011, .07, .000041, .12, .12, .30), (7000, .0015, .08, .000047, .14, -.12, .45), (260, .0024, .13, .000064, .12, .25, .8), (9000, .0019, .12, .000060, .16, .22, .25), (46, .0050, .40, .000110, .14, .45, .8))):
        s.haare(zahl, l, he, di, wo=lambda p, n, c: haut(c) * (frei(p) if l > .0024 else 1) * ober(n, p) * dicht(p, .013 * i, sch) * (1 if i != 3 else .15 + .85 * step(.012, -.004, p[:, 2])), wohin=strich, saat=3 + 40 * i, streu=st, biegen=bi)
    s.haare(60, .0095, .95, .00021, wo=lambda p, n, c: haut(c) * step(-.024, -.040, p[:, 2]) * step(0, .3, n[:, 1]), saat=4, biegen=.5)
    s.haare(46, .0070, .75, .00018, wo=lambda p, n, c: haut(c) * step(.3, .6, n[:, 1]) * step(.004, .028, p[:, 2]), saat=5, richtung=(0, 0, 1), biegen=.4)
    s.haare(18, .0046, .30, .00013, wo=lambda p, n, c: haut(c) * step(.044, .052, p[:, 2]) * step(-.2, .3, n[:, 1]), saat=6, richtung=(0, 0, 1), biegen=.3)
    s.haare(80, .0036, .6, .00013, wo=lambda p, n, c: haut(c) * frei(p) * step(.028, .038, np.abs(p[:, 0])), saat=7, biegen=.5)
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
    v, nn = np.concatenate([s.v, p.v]), np.concatenate([s.n, p.n]); s.f = np.concatenate([s.f, p.f + n]); s.c = np.concatenate([s.c, p.c])
    e = 2e-4; J = np.stack([(koenigin_form(v + np.eye(3)[i] * e) - koenigin_form(v - np.eye(3)[i] * e)) / (2 * e) for i in range(3)], -1)
    nn = np.einsum("nij,nj->ni", np.linalg.inv(J).transpose(0, 2, 1), nn); s.n = (nn / (np.linalg.norm(nn, axis=1, keepdims=True) + 1e-12)).astype(np.float32)
    s.v = koenigin_form(v).astype(np.float32); s.haar = [(koenigin_form(h).astype(np.float32), w) for h, w in s.haar]
    return s


def flaum(name, zahl, l, dick):
    """Königin: zu den Borsten kommt der sehr dichte, feine, anliegende Flaum der Art; erst er bricht den Glanz seidig statt wie Lack"""
    alt = A.TEILE[name]

    def bau():
        s = alt(); glatt = lambda p, n, c: (c[:, 3] < .7) * 1.
        s.haare(zahl, l, .08, dick, wo=glatt, saat=81, streu=.20, biegen=.15); s.haare(zahl // 6, l * 1.5, .14, dick * 1.15, wo=glatt, saat=82, streu=.3, biegen=.2); return s
    return bau


KERBEN = np.array([1.2, 2.3, 3.2, 4.05, 5.0, 6.0, 7.1, 8.1, 9.05, 10.0])      # Grenzen der elf Geißelglieder, im Scan gemessen (dünnste Stellen)


def geissel_form(v, f):
    """Beim Glätten des Scans gingen die Einschnürungen zwischen den Gliedern fast verloren: an den gemessenen Stellen wieder vertiefen.
    Die Totenstarre krümmt die Geißel stark, die Hälfte davon kommt heraus."""
    k = np.linspace(0, 11, 45); m = np.array([v[np.abs(v[:, 2] - a) < .16, :2].mean(0) for a in k]); z = v[:, 2]
    m = np.stack([np.interp(z, k, m[:, i]) for i in (0, 1)], 1); e = np.exp(-((z[:, None] - KERBEN) / .11) ** 2).max(1)
    v = v.copy(); v[:, :2] = m * .5 + (v[:, :2] - m) * (.86 - .16 * e)[:, None]
    return v, normalen(v, f)


def kiefer():
    """Kiefer aus dem Scan mit allen Zähnen (kieferteil.py); Borsten vor allem außen und am Kaurand"""
    s, q, v, n, f = lies("KieferA"); s.add(v, n, f, (0, 0, 0, 1)); s.fertig()
    s.haare(110, .070, .30, .0016, saat=9, richtung=(-.3, 0, 1), wo=lambda p, n, c: step(.1, .5, n[:, 1]), streu=.5)
    s.haare(32, .15, .75, .0036, saat=11, richtung=(.5, 0, 1), wo=lambda p, n, c: step(.35, .75, n[:, 0]) * step(.84, .7, p[:, 2]), streu=.3, biegen=.4)
    s.haare(38, .14, .60, .0038, saat=10, richtung=(-.2, 0, 1), wo=lambda p, n, c: step(.0, .4, n[:, 1]) * step(.80, .62, p[:, 2]))
    return s


def leib(alt):
    """Hinterleib: im Scan durch den Alkohol eingefallen, darum weiter die Form aus ameise.py, aber mit dem dichten anliegenden Flaum der Art"""
    def bau():
        s = alt(); s.haare(17000, .0042, .10, .000085, saat=71, richtung=(0, 0, -1), streu=.22, biegen=.2); s.haare(150, .0120, .70, .00022, saat=72, richtung=(0, 0, -1), biegen=.4); return s
    return bau


def rund(v, f, ecken=.45):
    """Beine und Schaft sind beim Trocknen eingefallen und kantig: der Querschnitt wird zu einer glatten, noch leicht flachen Ellipse, Dicke und Biegung bleiben"""
    L = v[:, 2].max(); k = np.linspace(v[:, 2].min(), L, 60); b = (k[1] - k[0]) * 1.3; T = []
    for a in k:
        q = v[np.abs(v[:, 2] - a) < b, :2]; m = q.mean(0); w = q - m; p = np.arctan2(w[:, 1], w[:, 0]); r = np.hypot(*w.T)
        M = np.stack([np.ones(len(p)), np.cos(p), np.sin(p), np.cos(2 * p), np.sin(2 * p)], 1); T.append(np.concatenate([m, np.linalg.lstsq(M, r, rcond=None)[0]]))
    from scipy.ndimage import gaussian_filter1d
    T = np.array(T); T = np.concatenate([T[:1], gaussian_filter1d(T, 1.2, axis=0)[1:-1], T[-1:]]); t = np.stack([np.interp(v[:, 2], k, T[:, i]) for i in range(7)], 1)
    w = v[:, :2] - t[:, :2]; p = np.arctan2(w[:, 1], w[:, 0]); r = t[:, 2] + t[:, 3] * np.cos(p) + t[:, 4] * np.sin(p) + ecken * (t[:, 5] * np.cos(2 * p) + t[:, 6] * np.sin(2 * p))
    e = step(.35, .9, np.minimum(v[:, 2], L - v[:, 2])); alt = np.hypot(*w.T); r = alt + (np.maximum(r, .05) - alt) * e * .92
    v = v.copy(); v[:, 0], v[:, 1] = t[:, 0] + r * np.cos(p), t[:, 1] + r * np.sin(p); return v, normalen(v, f)


def normalen(v, f):
    q = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]); n = np.zeros_like(v)
    for i in range(3):
        np.add.at(n, f[:, i], q)
    return n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)


def glied(name, ton, haare):
    def bau():
        s, q, v, n, f = lies(name); lang = dict(Schenkel=9., Schiene=9.5, Fuss=13., Schaft=11., Geissel=11.)[name]
        z_ = v[:, 2]
        if name == "Geissel":
            v, n = geissel_form(v, f)
        else:
            v, n = rund(v, f)
            if name == "Schaft":                              # hinter der Gelenkkugel ein schlanker Hals
                m = v[np.abs(z_ - .9) < .3, :2].mean(0); e = prof(z_, [(0, .55), (.75, .50), (1.3, .72), (2.2, 1)]); v[:, :2] = m + (v[:, :2] - m) * e[:, None]
            if name == "Fuss":                                # fünf Fußglieder, jedes vorn etwas breiter
                k = np.array([0, .44, .62, .75, .86, 1.0]) * 13; i = np.clip(np.searchsorted(k, z_) - 1, 0, 4); u = np.clip((z_ - k[i]) / (k[i + 1] - k[i]), 0, 1)
                a_ = np.linspace(z_.min() + .2, z_.max() - .2, 28); m = np.array([v[np.abs(z_ - a) < .4, :2].mean(0) for a in a_]); m = np.stack([np.interp(z_, a_, m[:, j]) for j in (0, 1)], 1)
                v[:, :2] = m + (v[:, :2] - m) * (.84 + .30 * u ** 1.6 - .34 * step(.90, 1.0, u) * (i < 4))[:, None]
            n = normalen(v, f)
        t = np.clip(v[:, 2] / lang, 0, 1); a = ton(t); s.add(v, n, f, np.stack([.10 * (a > .95), 0 * t, 0 * t, a], 1)); 
        if name == "Fuss":                                    # der Scan endet vor den Krallen (Rand des Röhrchens): Krallen aus nah.py
            u = np.linspace(0, 1, 18); e = v[v[:, 2] > 12.6].mean(0)
            for sd in (-1, 1):
                s.rohr(np.stack([e[0] + sd * (.12 + 1.5 * np.sin(u * 1.5)), e[1] + .3 * np.sin(u * 3) - 1.0 * u ** 2, 13.0 + 2.6 * u - .5 * u ** 2], 1), .40 * (1 - u) ** .6 + .02, 10, (0, 0, 0, .80))
        r = dict(Schenkel=(.40, .44), Schiene=(.40, .20), Fuss=(.22, 0), Schaft=(.50, .52), Geissel=(.32, 0))[name]      # Gelenkköpfe: schließen die offenen Enden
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
    s.haare(9000, .0026, .14, .000070, wo=lambda p, n, c: step(-.5, .2, n[:, 1]), saat=61, streu=.4)
    s.haare(70, .0125, 1.0, .00026, wo=lambda p, n, c: step(.5, .8, n[:, 1]), saat=62, biegen=.4)
    s.haare(260, .0045, .30, .00012, wo=lambda p, n, c: step(-.5, .1, n[:, 1]), saat=63, streu=.4)
    return s


TEILE = dict(
    KopfA=kopf, KopfK=kopf_koenigin, LeibK=flaum("LeibK", 90000, .0034, .000060), BrustK=flaum("BrustK", 50000, .0028, .000055), BrustA=brust, KieferA=kiefer,
    Schenkel=glied("Schenkel", lambda t: prof(t, [(0, .8), (.06, .70), (.18, .30), (.70, .28), (.86, .55), (.94, .9), (1, 1)]), ((2600, .34, .34, .0125, .40), (60, .62, .8, .024, .3))),
    Schiene=glied("Schiene", lambda t: prof(t, [(0, 1), (.07, .9), (.20, .50), (.62, .36), (.84, .52), (.95, .9), (1, 1)]), ((2800, .34, .38, .0125, .40), (70, .62, .7, .024, .3))),
    Fuss=glied("Fuss", lambda t: prof(t, [(0, 1), (.1, .85), (1, .9)]), ((1500, .50, .50, .0170, .25),)),
    Schaft=glied("Schaft", lambda t: prof(t, [(0, .9), (.10, .80), (.5, .62), (.9, .75), (1, 1)]), ((4600, .25, .45, .0145, .40), (110, .80, .95, .024, .3))),
    Geissel=glied("Geissel", lambda t: .58 + .20 * np.exp(-((t[:, None] * 11 - KERBEN) / .16) ** 2).max(1), ((8500, .15, .60, .0135, .30), (50, .34, .9, .015, .3))))

for _t in filter(None, os.environ.get("AE_SCAN_OHNE", "").split(",")):      # einzelne Teile weiter aus nah.py
    TEILE.pop(_t)

if AN:
    FUEHLER = np.load(os.path.join(ORDNER, "KopfA.npz"))["fuehler"]
    HUEFTEN = (((.0345, -.0281, -.0098), (.0364, -.0077, -.0368), (.0335, .0100, -.0569)), ((-.0442, .0013, .0055), (-.0188, -.0284, -.0179), (-.0252, .0033, -.0690)))      # rechts, links; vorn, Mitte, hinten
    LANG = {k: float(np.load(os.path.join(ORDNER, k + ".npz"))["lang"]) for k in ("Schaft", "Geissel")}; LANG["Schaft"] *= float(os.environ.get("AE_SCHAFT", "1"))
    A.TEILE.update(TEILE); A.TEILE["LeibA"] = leib(A.TEILE["LeibA"])
    import tier
    tier.SCAN_TEILE = tuple(TEILE)
