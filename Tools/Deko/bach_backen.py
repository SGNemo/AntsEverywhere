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
    K.save("SM_Bachfels", fels, "bachfels")
    # save() setzt Eckenfarben nur für seine eigenen Steinarten, darum hier von Hand und noch einmal
    a = fels.color_attributes.new("Sauber", "FLOAT_COLOR", "POINT")
    a.data.foreach_set("color", np.c_[sauber, trocken, sauber, np.ones(len(c))].astype(np.float32).ravel())
    fels.color_attributes.active_color = a
    K.save("SM_Bachfels", fels, "bachfels")
    w = netz("wasserfall", q["wv"], q["wf"])
    uv = w.uv_layers.new(name="UVMap")                    # U = quer in cm, V = Weg nach unten in cm: daran fließt das Material
    li = np.empty(len(w.loops), np.int64)
    w.loops.foreach_get("vertex_index", li)
    p = q["wv"][li]
    uv.data.foreach_set("uv", np.c_[p[:, 0], (-p[:, 1] - p[:, 2]) / math.sqrt(2)].astype(np.float32).ravel())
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
