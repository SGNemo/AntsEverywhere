# -*- coding: utf-8 -*-
"""Felsstufe und Wasserfall fürs Spiel: python3 bach.py stufe && python3 bach_backen.py [nur-kern]
Ergebnis: Rohdaten/Deko/SM_Bachfels.glb, SM_Wasserfall.glb, bach.json und SimCore/include/antsim/BachShapes.inc
(Bachlauf, feste Säulen der Felsen, Säulen unter dem Wasserfilm, Abstandsfeld für die Körper der Ameisen).
Nullpunkt der Formen: Spaltenmitte (175, 104), Höhe 0 = Wasserspiegel des Beckens."""
import json
import math
import os
import sys

import bpy
import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import backen as K  # noqa: E402

q = np.load(os.path.join(HERE, "out", "bach", "stufe.npz"))
K.reset()


def netz(name, v, f):
    me = bpy.data.meshes.new(name)
    me.from_pydata(np.asarray(v, float).tolist(), [], np.asarray(f, int).tolist())
    me.update()
    return me


def erdfuellung(v, f, st=.03, tief=.30):
    """Erde hinten in den Spalten zwischen den Felsen, sonst sieht man von vorn in ein schwarzes Loch. Nur fürs Auge: Im Kern sind
    diese Säulen ohnehin fest. Tiefenkarte von vorn (y klein = vorn); wo über einer Lücke noch Fels ist, steht tief cm dahinter Erde."""
    x0, z0 = v[:, 0].min(), v[:, 2].min() - .75        # bis unter den Boden: auch unter den untersten Felsen klafft sonst ein Loch
    nx, nz = int(np.ptp(v[:, 0]) / st) + 2, int((v[:, 2].max() - z0) / st) + 2
    d, t = np.full((nx, nz), 9.), v[f]
    for a in range(0, 9):
        for b in range(0, 9 - a):
            p = t[:, 0] * (8 - a - b) / 8 + t[:, 1] * a / 8 + t[:, 2] * b / 8
            np.minimum.at(d, (((p[:, 0] - x0) / st).astype(int), ((p[:, 2] - z0) / st).astype(int)), p[:, 1])
    zu = d < 9
    oben = np.flip(np.maximum.accumulate(np.flip(zu, 1), 1), 1)                       # Fels darüber
    seite = nd.binary_closing(np.pad(zu, 40), iterations=26)[40:-40, 40:-40] | zu     # nicht über den Umriss hinaus
    vorn = nd.maximum_filter(nd.minimum_filter(np.where(zu, d, 3.), size=25), size=25) # Tiefe der Felsen ringsum, schmale Spalten geschlossen
    x, z = np.meshgrid(x0 + st * np.arange(nx), z0 + st * np.arange(nz), indexing="ij")
    # unter dem untersten Fels: Unterkante und Tiefe des Steins darüber, von dort fällt die Erde als kleine Böschung nach vorn ab
    fuss = oben & (np.cumsum(zu, 1) == 0) & (z < .65)
    k = np.argmax(zu, 1)
    kante = np.minimum(np.where(zu.any(1), nd.minimum_filter(d, size=(1, 15))[np.arange(nx), k], 9.), 2.)[:, None]
    boesch = nd.gaussian_filter1d(kante, 6, axis=0) + .10 - .35 * np.clip(z0 + st * k[:, None] - z, 0, 1)
    y = nd.gaussian_filter(np.where(fuss, boesch, np.minimum(vorn, 2.) + tief), (3, 5))
    rng = np.random.default_rng(8)
    for k, fr in enumerate((4, 7, 12, 21, 36)):                                       # krümelig
        w = rng.uniform(0, 6, 4)
        y += .045 / (1 + k) * np.sin(x * fr + w[0] + 1.7 * np.sin(z * fr * .8 + w[1])) * np.cos(z * fr * 1.1 + w[2] + 1.3 * np.sin(x * fr * .7 + w[3]))
    da = nd.binary_dilation(nd.binary_opening(oben & seite & (d > y + .05) & (z < 1.35) & (np.abs(x) < 1.75) & (y < .9) | fuss & (np.abs(x) < 2.7) & (y < 1.6)), iterations=4)
    y = np.where(d < y + .05, np.maximum(y, d + .04), y)                                # am Rand hinter den Fels
    zelle = da[:-1, :-1] & da[1:, :-1] & da[1:, 1:] & da[:-1, 1:]
    ix = np.arange(nx * nz).reshape(nx, nz)
    i, j = np.nonzero(zelle)
    a, b, c, e = ix[i, j], ix[i + 1, j], ix[i + 1, j + 1], ix[i, j + 1]
    g = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, e], 1)])              # zeigt nach vorn (-y)
    n, inv = np.unique(g, return_inverse=True)
    return np.stack([x, y, z], 2).reshape(-1, 3)[n], inv.reshape(-1, 3)


fels = netz("bachfels", q["fv"], q["ff"])
if "nur-kern" not in sys.argv:
    # Eckenfarbe wie bei den anderen Steinen: R = 1 sauber, 0 Erde; G = 1 trocken, 0 nass (STEIN_HLSL)
    c = q["fv"]
    r = np.random.default_rng(3)
    ns = sum(np.sin(c @ (w := r.normal(size=3) * f) + r.uniform(0, 6)) / k for k, f in enumerate((3, 4, 6, 9, 13, 19), 1)) / 2.0
    d, _ = cKDTree(q["wv"]).query(c)
    trocken = np.clip((d - .10 - .07 * ns) / .16, 0, 1)
    trocken = np.minimum(trocken, np.clip((c[:, 2] - .10 - .06 * ns) / .12, 0, 1))          # am Becken zieht das Wasser hoch
    sauber = np.clip((c[:, 2] + .15 + .18 * ns) / .35, .0, 1)
    ev, ef = erdfuellung(q["fv"], q["ff"])
    print("Erde in den Spalten:", len(ef), "Dreiecke")
    voll = netz("bachfels_voll", np.r_[q["fv"], ev], np.r_[q["ff"], ef + len(q["fv"])])
    sauber, trocken = np.r_[sauber, np.zeros(len(ev))], np.r_[trocken, np.full(len(ev), .75)]
    a = voll.color_attributes.new("Sauber", "FLOAT_COLOR", "POINT")
    a.data.foreach_set("color", np.c_[sauber, trocken, sauber, np.ones(len(sauber))].astype(np.float32).ravel())
    voll.color_attributes.active_color = a
    K.save("SM_Bachfels", voll, "bachfels")
    # Nur die Vorderseite: Die Form ist durchscheinend und einseitig gezeichnet, Rückseite und Randkante sähe man als harten Streifen.
    # Vorder- und Rückseite haben eigene Punkte, erst alle vorderen; Randvierecke sind die, die beide verbinden.
    halb = len(q["wv"]) // 2
    g = q["wf"] < halb
    rand = np.unique(q["wf"][g.any(1) & ~g.all(1)])
    rand = rand[rand < halb]
    wv = q["wv"][:halb]
    w = netz("wasserfall", wv, q["wf"][g.all(1)])
    uv = w.uv_layers.new(name="UVMap")                    # U = quer in cm, V = Weg nach unten in cm: daran fließt das Material
    li = np.empty(len(w.loops), np.int64)
    w.loops.foreach_get("vertex_index", li)
    p = wv[li]
    uv.data.foreach_set("uv", np.c_[p[:, 0], (-p[:, 1] - p[:, 2]) / math.sqrt(2)].astype(np.float32).ravel())
    print("Wasserfall Mitte unten", wv[wv[:, 2] < .1].mean(0).round(2))
    # Eckenfarbe R = Abstand zum Rand des Films (1 = 0,15 cm), dort läuft er weich aus (FALL_HLSL)
    d, _ = cKDTree(wv[rand]).query(wv)
    r_ = np.clip(d / .15, 0, 1)
    # G = 1, wo das Wasser frei vor dem Fels fällt (Luft dahinter), B = 1 kurz nach dem Aufschlag auf Fels oder Becken
    luft, _ = cKDTree(q["fv"]).query(wv)
    frei = np.clip((luft - .12) / .15, 0, 1)
    auf = np.clip(1 - (wv[:, 2] + .05) / .30, 0, 1)
    a = w.color_attributes.new("Rand", "FLOAT_COLOR", "POINT")
    a.data.foreach_set("color", np.c_[r_, frei, auf, np.ones(len(r_))].astype(np.float32).ravel())
    w.color_attributes.active_color = a
    print("Randpunkte des Wasserfalls:", len(rand), "von", halb)
    K.save("SM_Wasserfall", w, "wasserfall")
    with open(os.path.join(K.OUT, "bach.json"), "w", encoding="utf-8") as f:
        json.dump({k: v for k, v in K.manifest.items()}, f, indent=1, sort_keys=True)

K.add_solid("Bachfels", fels, 15)
(name, cols), (_, a0, dim, data) = K.solids[-1], K.felder[-1]
film = sorted({(int(math.floor(x * 10 + .5)), int(math.floor(y * 10 + .5))) for x, y, z in q["wv"] if z > .15})
l = q["lauf"]
s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(l[:, :2], axis=0), axis=1))]
l = np.stack([np.interp(np.linspace(0, s[-1], 96), s, l[:, k]) for k in range(4)], 1)
with open(os.path.join(HERE, "..", "..", "SimCore", "include", "antsim", "BachShapes.inc"), "w", encoding="utf-8") as f:
    f.write("// Erzeugt von Tools/Deko/bach_backen.py – nicht von Hand ändern.\n"
            "// Bachlauf von der Felsstufe zum Tümpel: { x, z, halbe Breite, Tiefe } in Zellen (Terrarium 200 x 120), gleiche Abstände.\n"
            "static const float BachLauf[][4] = {\n")
    for x, y, b, t in l:
        f.write("    {%.2ff,%.2ff,%.2ff,%.2ff},\n" % ((x + 10) * 10 - .5, (y + 6) * 10 - .5, b * 10, t * 10))
    f.write("};\n// Felsstufe in 1-mm-Säulen, wie in DecoShapes.inc\nstatic const DecoColumn DecoBachfels[] = {\n")
    for i in range(0, len(cols), 12):
        f.write("    " + " ".join("{%d,%d,%d,%d}," % c for c in cols[i:i + 12]) + "\n")
    f.write("};\n// Säulen { dx, dz }, über die das Wasser fällt\nstatic const short BachFilm[][2] = {\n")
    for i in range(0, len(film), 16):
        f.write("    " + " ".join("{%d,%d}," % c for c in film[i:i + 16]) + "\n")
    f.write("};\nstatic const signed char DecoFieldBachfels[] = {\n")
    for i in range(0, len(data), 40):
        f.write(",".join(map(str, data[i:i + 40])) + ",\n")
    f.write("};\nstatic const DecoField DecoInfoBachfels = { DecoFieldBachfels, %d, %d, %d, %d, %d, %d };\n" % (a0[0], a0[2], a0[1], dim[0], dim[2], dim[1]))
print("Säulen", len(cols), "Film", len(film), "Feld", dim)
