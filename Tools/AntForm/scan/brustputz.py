# -*- coding: utf-8 -*-
"""Säubert die Brust aus dem Scan: ausgefranste Schnittränder (Stiel, Beine) und eingefallene Stellen.   python3 brustputz.py ROH.npz ZIEL.npz
Die Hüften stehen links und rechts verschieden, darum wird hier nicht gemittelt, nur geschlossen, geöffnet und geglättet."""
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from scipy import ndimage as nd

import fast_simplification
import kopfputz as K

q = dict(np.load(sys.argv[1])); v, n = q["v"].astype(np.float32), q["n"] / 32000.
K.LO = v.min(0) - .012; K.N = np.ceil((np.ptp(v, axis=0) + .024) / K.H).astype(int); ab = K.abstand
# Das Netz hat an Hals, Stiel und Beinen offene Schnitte. Die Windungszahl sagt trotzdem, was innen liegt, und deckelt die Löcher glatt.
g, t = fast_simplification.simplify(v, q["f"].astype(np.int32), target_count=2000); A = g[t].astype(np.float32); s = 5; ax = [K.LO[i] + K.H * s * np.arange(K.N[i] // s + 2) for i in range(3)]
P = np.stack(np.meshgrid(*ax, indexing="ij"), -1).reshape(-1, 3).astype(np.float32); 

def windung(p):
    a, b, c = (A[None, :, k] - p[:, None] for k in range(3)); la, lb, lc = (np.sqrt(np.einsum("ijk,ijk->ij", x, x)) for x in (a, b, c)); pr = lambda x, y: np.einsum("ijk,ijk->ij", x, y)
    return np.arctan2(pr(a, np.cross(b, c)), la * lb * lc + pr(a, b) * lc + pr(b, c) * la + pr(c, a) * lb).sum(1) / (2 * np.pi)


with ThreadPoolExecutor(4) as pool:
    W = np.concatenate(list(pool.map(windung, np.array_split(P, len(P) // 1000)))).reshape([len(x) for x in ax])
W = nd.map_coordinates(W, np.stack(np.meshgrid(*[np.arange(m) / s for m in K.N], indexing="ij")), order=1); print("innen", (np.abs(W) > .5).mean())
nah = np.zeros(K.N, bool); nah[tuple(np.round((v - K.LO) / K.H).astype(int).T)] = 1; nah = nd.binary_dilation(nah, iterations=2)
D = K.feld(v, n); D = np.where(nah, D, np.where(np.abs(W) > .5, -1, 1) * np.abs(D)); D = np.where(nah, D, ab(D < 0))
z = (K.LO[2] + K.H * np.arange(K.N[2]))[None, None, :]
zu = ab(ab(D < 0) < .0012) + .0012                                             # Poren schließen, Nähte zwischen den Platten bleiben
kern = ab(zu < 0) < -.0024; l, _ = nd.label(kern); kern = l == np.bincount(l.ravel())[1:].argmax() + 1; offen = ab(kern) - .0024      # Fetzen abschneiden
E = np.maximum(np.minimum(D, zu), offen); a, b = nd.gaussian_filter(E, .0009 / K.H), nd.gaussian_filter(E, .0015 / K.H)
y = (K.LO[1] + K.H * np.arange(K.N[1]))[None, :, None]; D = a + (b - a) * .7 * K.step(-.012, .004, y)      # oben straff, unten bleiben Hüften und Nähte
v, n, f = K.groesstes(*K.netz(D.astype(np.float32), K.LO, K.H)); print("Punkte", len(v), v.min(0), v.max(0))
q.update(v=v.astype(np.float32), n=np.round(n * 32000).astype(np.int16), f=f.astype(np.int32)); np.savez_compressed(sys.argv[2], **q)
