# -*- coding: utf-8 -*-
"""Macht aus dem Scan-Kopf (kopfteil.py) einen Kopf wie vom lebenden Tier: das Präparat ist eingedellt, die Fühlergruben sind nach dem
Abtrennen der Fühler ausgefranst, Kiefer und Taster kleben zusammen.   python3 kopfputz.py KOPF_ROH.npz ZIEL.npz
Schritte: Abstandsfeld aus dem Netz, linke und rechte Hälfte mitteln, glätten (am Scheitel stark), Kiefer und Taster abschneiden,
Gruben zufüllen und als flache Mulde neu anlegen, Augen als feine Facetten auf der echten Wölbung."""
import sys

import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from skimage.measure import marching_cubes

H, LO, N = .0005, np.array([-.054, -.062, -.056]), np.array([217, 236, 270])         # oben Luft für das Schließen der Gruben
RAND = np.array([(0, .0502), (.0034, .0500), (.0075, .0489), (.0125, .0471), (.0170, .0449), (.0208, .0431), (.0270, .0413), (.0300, .0402), (.0345, .0382)])      # Vorderrand von Stirnschild und Wangen, im rohen Scan abgelesen: ein weiches V, darunter kommen die Kiefer hervor
GRUBE = np.array([.0196, .0262, .0112])              # Mitte der Fühlergrube auf der Oberfläche (links gespiegelt)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def feld(v, n):
    """vorzeichenbehafteter Abstand im Streifen um die Fläche, gekappt"""
    b = np.zeros(N, bool); b[tuple(np.round((v - LO) / H).astype(int).T)] = 1
    nah = nd.distance_transform_edt(~b) < 9; P = LO + np.argwhere(nah) * H
    d, k = cKDTree(v).query(P, k=4, workers=-1); w = 1 / (d + 1e-5) ** 2; w /= w.sum(1, keepdims=True)
    s = (np.einsum("ijk,ijk->ij", P[:, None] - v[k], n[k]) * w).sum(1); s = np.where(np.abs(s) > d[:, 0], np.sign(s) * d[:, 0], s)
    D = np.full(N, .0045, np.float32); D[nah] = s; a, _ = nd.label(D > 0); aus = a == a[0, 0, 0]
    return np.clip(np.where(aus | (nah & (D <= 0)), D, -.0045), -.0045, .0045)


def abstand(innen):
    return ((nd.distance_transform_edt(~innen) - nd.distance_transform_edt(innen)) * H).astype(np.float32)


def putzen(D):
    x, y, z = np.meshgrid(*[LO[i] + H * np.arange(N[i]) for i in range(3)], indexing="ij", sparse=True); ax = np.abs(x)
    D = (D + D[::-1]) / 2                                                      # Dellen sitzen auf jeder Seite anders, der Bauplan ist gleich
    innen = D < 0
    # Taster und Fetzen: alles, was dünner ist als etwa 60 µm
    e = abstand(innen); kern = e < -.0032; a, m = nd.label(kern); kern = a == np.bincount(a.ravel())[1:].argmax() + 1
    offen = abstand(kern) < .0034
    D = np.maximum(D, np.where(y < .004, abstand(offen), -1))
    # Fühlergruben: schließen (Kugel von etwa 90 µm), nur in ihrer Umgebung
    r = np.sqrt((ax - GRUBE[0]) ** 2 + (y - .020) ** 2 + (z - GRUBE[2]) ** 2); w = step(.0215, .0150, r)
    q = abstand(D < 0); zu = abstand(q < .0125) + .0125
    D = D + (np.minimum(D, zu) - D) * w
    # glätten: überall fein, Scheitel, Schläfen und Wangen stark, damit keine Beulen bleiben; Stirnschild und Augenrand behalten ihre Form
    f1, f2, f3 = (nd.gaussian_filter(D, s / H) for s in (.0011, .0024, .0046))
    rund = step(.020, .004, z) * step(-.050, -.040, z)
    D = f1 + (f2 - f1) * np.maximum(step(.040, .030, z), w); D = D + (f3 - D) * .85 * np.maximum(np.maximum(rund, .8 * w), .95 * step(.029, .021, ax) * step(.046, .037, z) * step(-.050, -.040, z) * step(-.004, .004, y))
    return D, (x, y, z, ax)


def netz(D, lo, h):
    v, f, _, _ = marching_cubes(D, 0., spacing=(h,) * 3)
    g = np.stack([nd.map_coordinates(q, (v / h).T, order=1) for q in np.gradient(nd.gaussian_filter(D, .8))], 1); g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-12
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
    if (np.einsum("ij,ij->i", np.cross(b - a, c - a), g[f[:, 0]]) > 0).mean() < .5:
        f = f[:, ::-1]
    return (v + lo).astype(np.float32), g, f


def groesstes(v, n, f):
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    _, l = connected_components(coo_matrix((np.ones(len(f) * 3), (f.ravel(), np.roll(f, 1, 1).ravel())), shape=(len(v),) * 2), directed=False)
    k = l == np.bincount(l).argmax(); neu = np.cumsum(k) - 1; f = f[k[f[:, 0]]]; return v[k], n[k], neu[f]


def auge(D, mitte, achsen, a=.00090, hoehe=.00005, h=.000095):
    """rechtes Auge: die echte Wölbung als Höhenbild entlang der Augenachse, darauf ein Sechseckgitter aus kleinen Linsen (je Linse sauber abgetastet, sonst entstehen Streifen).
    Zum Rand hin werden die Linsen flach, eine feine Furche trennt sie vom Kopf, dann sinkt die Fläche unter die Haut."""
    N_, U, V, ru, rv = achsen; nu, nv = int(2.32 * ru / h), int(2.32 * rv / h); pu, pv = np.meshgrid((np.arange(nu) - nu / 2) * h, (np.arange(nv) - nv / 2) * h, indexing="ij")
    s = nd.gaussian_filter(D, .0020 / H); t = np.arange(-.016, .012, .0002); g = np.meshgrid(np.arange(0, nu, 6), np.arange(0, nv, 6), indexing="ij"); P = mitte + pu[tuple(g)][..., None] * U + pv[tuple(g)][..., None] * V
    W = nd.map_coordinates(s, ((P[..., None, :] + t[:, None] * N_ - LO) / H).reshape(-1, 3).T, order=1).reshape(*P.shape[:2], -1); k = (W < 0).cumsum(-1).argmax(-1); hoch = np.where((W < 0).any(-1), t[k], -.016)      # äußerste Stelle, an der noch Kopf ist
    hoch = nd.gaussian_filter(hoch, 1.5); Z = nd.map_coordinates(hoch, np.stack([np.arange(nu)[:, None] / 6 + 0 * pv, np.arange(nv)[None] / 6 + 0 * pu]), order=3, mode="nearest")
    el = np.sqrt((pu / ru) ** 2 + (pv / rv) ** 2); r = np.random.default_rng(12); u, w = pu / a, pv / (a * 3 ** .5); best = np.full(u.shape, 9.); ton = np.ones(u.shape)
    for o in (0, .5):                                                     # zwei versetzte Rechteckgitter ergeben das Sechseckgitter, jede Linse sitzt und wölbt sich ein wenig anders
        cu, cw = np.round(u - o).astype(int), np.round(w - o).astype(int); st = r.normal(0, .035, (2, 90, 90)); st[1] /= 3 ** .5; kr = r.normal(1, .10, (90, 90)); q = (cu + 45, cw + 45)
        d = (u - o - cu - st[0][q]) ** 2 + 3 * (w - o - cw - st[1][q]) ** 2; m = d < best; best = np.where(m, d, best); ton = np.where(m, kr[q], ton)
    Z = Z + .0024 * np.clip(1 - el ** 2, 0, 1) + hoehe * ton * np.clip(1 - best / .32, 0, 1) * step(1.05, .97, el) - .00030 * np.exp(-((el - .985) / .035) ** 2) - .0045 * step(.985, 1.14, el)
    v = mitte + pu[..., None] * U + pv[..., None] * V + Z[..., None] * N_; gu, gv = np.gradient(Z, h); n = N_ - gu[..., None] * U - gv[..., None] * V; n /= np.linalg.norm(n, axis=-1, keepdims=True)
    i = np.arange(nu * nv).reshape(nu, nv); b = (el < 1.15); f = np.concatenate([np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:]], -1)[b[:-1, :-1]], np.stack([i[:-1, :-1], i[1:, 1:], i[:-1, 1:]], -1)[b[:-1, :-1]]])
    if np.dot(np.cross(U, V), N_) < 0:
        f = f[:, ::-1]
    linse = step(.285, .13, best) * step(1.0, .93, el) * np.clip(ton, .8, 1.1) / 1.1                 # 1 = Mitte der Linse, 0 = Fuge
    k, f = np.unique(f, return_inverse=True); return v.reshape(-1, 3)[k], n.reshape(-1, 3)[k], f.reshape(-1, 3), linse.reshape(-1)[k]


if __name__ == "__main__":
    q = np.load(sys.argv[1]); v = q["v"].astype(np.float32); n = q["n"] / 32000.
    D, (x, y, z, ax) = putzen(feld(v, n))
    # Kiefer ab: Schnitt knapp vor dem Vorderrand des Stirnschilds, Rand rund; dahinter ein Polster, damit man nicht hineinsieht
    s = z - np.interp(ax, *RAND.T); k = .0016; t = np.clip(.5 + .5 * (s - D) / k, 0, 1); D = D + (s - D) * t + k * t * (1 - t)
    D = np.minimum(D, (np.sqrt((x / .0175) ** 2 + ((y + .0045) / .0055) ** 2 + ((z - .0490) / .0085) ** 2) - 1) * .0050)
    # Stirnschild: sanft gewölbt mit Mittelkiel, ringsum eine feine Naht
    cl = z - (.0190 + .55 * (np.sqrt(np.maximum(ax - .003, 0) ** 2 + .0050 ** 2) - .0050)); rand = .0215 + .12 * (.045 - z); vorn = step(.004, .012, y)
    D = D - vorn * step(-.004, .014, cl) * step(rand + .002, rand - .006, ax) * (.0013 * np.exp(-(ax / .0130) ** 2) + .00012 * np.exp(-(ax / .0022) ** 2))
    D = D + vorn * .00016 * np.exp(-(np.minimum(np.abs(cl), np.where(cl > 0, np.abs(ax - rand), 1)) / .00075) ** 2) * step(rand + .002, rand + .0005, ax) * step(-.002, 0., cl)
    # neue Grube: flache, saubere Mulde
    r = np.sqrt((ax - GRUBE[0]) ** 2 + ((z - GRUBE[2] - .001) / 1.35) ** 2)
    ober = step(.010, .018, y); D = D + ober * (.0034 * np.exp(-(r / .0040) ** 2) - .0007 * np.exp(-((ax - .0138 - .10 * (.012 - z)) / .0020) ** 2) * step(-.002, .006, z) * step(.022, .014, z))      # dazu die kurze, flache Stirnleiste
    au = v[q["g"] > 128].copy(); au[:, 0] = np.abs(au[:, 0]); m = au.mean(0); u, s_, vt = np.linalg.svd(au - m, full_matrices=False); V, U, A = vt
    A = A * np.sign(A[0]); ru, rv = np.percentile(np.abs((au - m) @ U), 98) * 1.16, np.percentile(np.abs((au - m) @ V), 98) * 1.16; print("Auge", m, "halbe Achsen", ru, rv, "Richtung", A)
    kv, kn, kf = groesstes(*netz(D, LO, H)); ev, en, ef, el = auge(D, m, (A, U, V, ru, rv)); sp = np.array([-1, 1, 1])
    V_ = np.concatenate([kv, ev, ev * sp]); N_ = np.concatenate([kn, en, en * sp]); F = np.concatenate([kf, ef + len(kv), ef[:, ::-1] + len(kv) + len(ev)])
    g = np.zeros(len(V_), np.uint8); e = V_[len(kv):].copy(); e[:, 0] = np.abs(e[:, 0]); g[len(kv):] = 255 * step(1.05, .91, np.hypot((e - m) @ U / ru, (e - m) @ V / rv))
    # Punkt der Grube auf der Haut
    p = np.array([0, .0012, 0]) + kv[(np.abs(kv[:, 0] - GRUBE[0]) < .0006) & (np.abs(kv[:, 2] - GRUBE[2] - .001) < .0006) & (kv[:, 1] > .01)].mean(0); print("Fühlergelenk", p, "Punkte", len(V_), "Dreiecke", len(F))
    np.savez_compressed(sys.argv[2], v=V_.astype(np.float32), n=np.round(N_ * 32000).astype(np.int16), f=F.astype(np.int32), g=g, linse=np.concatenate([0 * kv[:, 0], el, el]).__mul__(255).astype(np.uint8), fuehler=np.array([p, p * sp]), auge=np.array([m, m * sp]))
