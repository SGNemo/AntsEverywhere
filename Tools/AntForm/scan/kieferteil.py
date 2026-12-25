# -*- coding: utf-8 -*-
"""Löst einen Kiefer aus dem rohen Scan-Kopf: einer der beiden liegt beim Scan-Tier ganz obenauf, mit allen Zähnen. Der andere ist im Film sein Spiegelbild.
   python3 kieferteil.py KOPF_ROH.npz ZIEL.npz      Achsen: x außen, y oben, z vorn, Ursprung im Gelenk, Länge 1 = .0385 cm
Die Oberseite ist ein Höhenbild aus dem Scan. Kaurand und Rand des Stirnschilds sind darin von Hand nachgezogen (Punkte unten), Borsten werden überbrückt."""
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
from scipy.interpolate import RBFInterpolator

import kopfputz as K

GELENK, KL, h = np.array([-.0215, -.0042, .0405]), .0385, .0002
NX, NZ, X0, Z1 = 300, 180, -.030, .076                                        # Höhenbild; Punkte unten in Viertelpixeln (x nach rechts, Zeile von oben)
ZAEHNE = [(748, 74), (706, 116), (664, 146), (656, 200), (634, 256), (632, 314), (622, 370), (608, 424), (600, 474)]      # Spitzen der neun Zähne im Scan, der vorderste ist der längste
KAURAND = [ZAEHNE[0]]                                                          # die Kerben dazwischen sind im Scan rund und flach, darum etwas tiefer nachgezogen
for i_, (a_, b_) in enumerate(zip(ZAEHNE, ZAEHNE[1:])):
    t_ = 60 - 4.4 * i_; m_ = (a_[0] * .35 + b_[0] * .65, a_[1] * .35 + b_[1] * .65); q_ = np.array([-(b_[1] - a_[1]), b_[0] - a_[0]], float); q_ /= np.hypot(*q_)
    KAURAND += [(a_[0] + 1, a_[1] + 9), (m_[0] + q_[0] * t_, m_[1] + q_[1] * t_ * .4), (b_[0] - 5, b_[1] - 6), b_]
KAURAND += [(592, 492), (606, 530), (616, 670)]
SCHILD = [(440, 670), (330, 690), (200, 712), (110, 706), (52, 660), (34, 580), (0, 480), (0, 0), (742, 0)]         # knapp unter dem Rand des Stirnschilds, dann außen herum


def smax(a, b, k):
    t = np.clip(.5 + .5 * (a - b) / k, 0, 1); return b + (a - b) * t + k * t * (1 - t)


def maske(p):
    m = Image.new("L", (NX * 4, NZ * 4)); ImageDraw.Draw(m).polygon(p, fill=255); return np.asarray(m.resize((NX, NZ), Image.BOX)).T[:, ::-1] / 255.


q = np.load(sys.argv[1]); v = q["v"]; v = v[(v[:, 2] > .040) & (q["n"][:, 1] > 1500) & (v[:, 1] > -.02)]
Y = np.full((NX, NZ), -.03); i = ((v[:, 0] - X0) / h).astype(int).clip(0, NX - 1); j = ((v[:, 2] - (Z1 - NZ * h)) / h).astype(int).clip(0, NZ - 1); np.maximum.at(Y, (i, j), v[:, 1])
Y = nd.grey_closing(Y, 3); da = nd.binary_fill_holes(nd.binary_opening(Y > -.025, iterations=2))
form = maske(KAURAND + SCHILD) > .5
# Borsten, Poren und Stirnschild herausnehmen und die Fläche dort glatt fortsetzen
weg = np.maximum.reduce([maske(p) for p in ([(490, 380), (556, 312), (640, 312), (700, 560), (420, 560)], [(440, 520), (300, 590), (190, 650), (40, 690), (0, 720), (900, 720), (700, 500)], [(345, 445), (430, 445), (430, 525), (345, 525)])]) > .1
gut = da & form & ~weg & (np.abs(Y - nd.median_filter(Y, 11)) < .0008); p = np.argwhere(gut); g = np.argwhere(np.ones_like(da))
r = p[np.random.default_rng(1).choice(len(p), 2500, False)]; R = RBFInterpolator(r, Y[tuple(r.T)], smoothing=30, neighbors=60, kernel="linear")(g).reshape(Y.shape)
F = np.where(nd.gaussian_filter(gut * 1., 1.) > .6, Y, R); F = nd.gaussian_filter(F, 1.3)
m = form & (nd.binary_dilation(da, iterations=3) | weg)
rand = nd.gaussian_filter((nd.distance_transform_edt(~m) - nd.distance_transform_edt(m)) * h, .4)
kau = nd.gaussian_filter(maske([(640, 92), (688, 92), (694, 40), (790, 40), (770, 720), (540, 720), (540, 480), (480, 330), (500, 200)]), 5)      # Zähne scharf, Außenkante rund und ohne Treppen
# am Außenrand und an der Spitze sieht der Scan von oben nur noch die steile Wand: dort die Fläche aus dem Inneren mit ihrer Neigung fortsetzen (örtliche Ebenen)
dt = nd.distance_transform_edt(m); w = (dt > 5) * 1. + 1e-9; w[:, :8] = 1e-9; I, J = np.meshgrid(np.arange(NX), np.arange(NZ), indexing="ij"); G_ = lambda a: nd.gaussian_filter(a * w, 6)
b = [np.ones(F.shape), (I - NX / 2) / 50, (J - NZ / 2) / 50]; M = np.array([[G_(p_ * q_) for q_ in b] for p_ in b]).transpose(2, 3, 0, 1); r_ = np.array([G_(p_ * F) for p_ in b]).transpose(1, 2, 0)
E_ = np.einsum("ijk,kij->ij", np.linalg.solve(M / M[..., :1, :1] + 1e-7 * np.eye(3), (r_ / M[..., 0, 0, None])[..., None])[..., 0], np.array(b))
spitze = nd.gaussian_filter(maske([(480, 0), (780, 0), (780, 140), (690, 146), (480, 160)]), 3)
F = F + (E_ - F) * np.maximum(K.step(12, 6, dt) * (1 - kau), .08 * spitze)
gx, gz = np.gradient(F, h); st = np.sqrt(1 + np.minimum(gx ** 2 + gz ** 2, 9))
y0, y1 = -.026, .010; y = np.arange(y0, y1, h)[None, :, None]; dick = (.0052 - .0022 * K.step(.060, .074, Z1 - NZ * h + h * np.arange(NZ)))[None, None, :]
d = smax((y - F[:, None, :]) / st[:, None, :], (np.minimum(nd.gaussian_filter(F, 5), F)[:, None, :] - dick * (1 + (nd.gaussian_filter(st, 3) - 1) * nd.gaussian_filter(spitze, 4))[:, None, :] - y) / st[:, None, :], .0014); aussen = nd.gaussian_filter(rand, 5); rand = aussen + (rand - aussen) * kau; d = smax(d, rand[:, None, :], (.0019 - .0014 * kau)[:, None, :])
d = np.pad(d, 1, constant_values=.002).astype(np.float32); d = nd.gaussian_filter(d, .55)
v, n, f = K.groesstes(*K.netz(d, np.array([X0 - h / 2, y0 - h, Z1 - NZ * h - h / 2]), h))
v = (v - GELENK) / KL * [-1, 1, 1]; n = n * [-1, 1, 1]; f = f[:, ::-1]; print("Punkte", len(v), v.min(0), v.max(0))
np.savez_compressed(sys.argv[2], v=v.astype(np.float32), n=np.round(n * 32000).astype(np.int16), f=f.astype(np.int32))
