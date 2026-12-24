# -*- coding: utf-8 -*-
"""Felsstufe und Wasserfall fürs Spiel: python3 felsfall.py && python3 bach_backen.py [nur-kern]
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


fels = netz("bachfels", q["fv"], q["ff"])
if "nur-kern" not in sys.argv:
    # Eckenfarbe wie bei den anderen Steinen: R = 1 sauber, 0 Erde; G = 1 trocken, 0 nass (STEIN_HLSL)
    c = q["fv"]
    r = np.random.default_rng(3)
    ns = sum(np.sin(c @ (w := r.normal(size=3) * f) + r.uniform(0, 6)) / k for k, f in enumerate((3, 4, 6, 9, 13, 19), 1)) / 2.0
    d, _ = cKDTree(q["wv"]).query(c)
    trocken = np.clip((d - .30 - .22 * ns) / .34, 0, 1)                                      # Spritzwasser: breiter, unregelmäßiger nasser Hof
    trocken = np.minimum(trocken, np.clip(1.2 - 1.3 * (c[:, 1] + .1 * ns - .25) * (abs(c[:, 0] + .1) < 1.1) * (c[:, 2] < 2.1), .15, 1))   # Rückwand der Nische
    trocken = np.minimum(trocken, np.clip((c[:, 2] - .10 - .06 * ns) / .12, 0, 1))          # am Becken zieht das Wasser hoch
    sauber = np.clip((c[:, 2] + .15 + .18 * ns) / .35, .0, 1)
    voll = netz("bachfels_voll", q["fv"], q["ff"])
    a = voll.color_attributes.new("Sauber", "FLOAT_COLOR", "POINT")
    a.data.foreach_set("color", np.c_[sauber, trocken, sauber, np.ones(len(sauber))].astype(np.float32).ravel())
    voll.color_attributes.active_color = a
    K.save("SM_Bachfels", voll, "bachfels")
    # Wasserhaut aus felsfall.py: UV = (quer cm, Laufzeit in 1/12 s), daran fließt das Material: Wo das Wasser schnell ist, zieht sich das Muster von
    # selbst in die Länge. Eckenfarbe: R = Abstand zum Rand (1 = 0,1 cm), G = Luft im Wasser (weiß), B = Fuß über dem Becken.
    w = netz("wasserfall", q["wv"], q["wf"])
    w.polygons.foreach_set("use_smooth", np.ones(len(w.polygons), bool))
    uv = w.uv_layers.new(name="UVMap")
    li = np.empty(len(w.loops), np.int64)
    w.loops.foreach_get("vertex_index", li)
    wd = q["wd"][li]
    uv.data.foreach_set("uv", np.c_[wd[:, 3], wd[:, 4] * 12].astype(np.float32).ravel())
    a = w.color_attributes.new("Rand", "FLOAT_COLOR", "POINT")
    a.data.foreach_set("color", np.c_[q["wd"][:, :3], np.ones(len(q["wd"]))].astype(np.float32).ravel())
    w.color_attributes.active_color = a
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
