# -*- coding: utf-8 -*-
"""Feste Körper der Biotop-Felsen und dicken Äste für die Simulation: python3 fels_backen.py (nach biotop_backen.py, liest out/biotop.blend).
Schreibt SimCore/include/antsim/RockShapes.inc im selben Format wie DecoShapes.inc."""
import os

import bpy

import backen as b

INC = os.path.join(os.path.dirname(b.INC), "RockShapes.inc")

if __name__ == "__main__":
    bpy.ops.wm.open_mainfile(filepath=os.path.join(b.HERE, "out", "biotop.blend"))
    for k in "ABCDEFGHIJKL":
        b.add_solid("Fels" + k, bpy.data.meshes["V_SM_Fels_" + k], 5)
    for k in "AB":
        b.add_solid("Ast" + k, bpy.data.meshes["V_SM_Ast_" + k], 2)
    b.add_solid("Stamm", bpy.data.meshes["V_SM_Stamm"], 4)
    with open(INC, "w", encoding="utf-8") as f:
        f.write("// Erzeugt von Tools/Deko/fels_backen.py – nicht von Hand ändern. Aufbau wie DecoShapes.inc.\n")
        for n, cols in b.solids:
            f.write("static const DecoColumn Deco%s[] = {\n" % n)
            for i in range(0, len(cols), 12):
                f.write("    " + " ".join("{%d,%d,%d,%d}," % c for c in cols[i:i + 12]) + "\n")
            f.write("};\n")
        for n, a0, dim, data in b.felder:
            f.write("static const signed char DecoField%s[] = {\n" % n)
            for i in range(0, len(data), 40):
                f.write(",".join(map(str, data[i:i + 40])) + ",\n")
            f.write("};\n")
            f.write("static const DecoField DecoInfo%s = { DecoField%s, %d, %d, %d, %d, %d, %d };\n" % (n, n, a0[0], a0[2], a0[1], dim[0], dim[2], dim[1]))
    print({n: (len(c), max(q[3] for q in c)) for n, c in b.solids}, os.path.getsize(INC))
