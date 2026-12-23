# -*- coding: utf-8 -*-
"""Rechnet eine mit film3d.py --blend gepackte Einstellung auf der Grafikkarte. Braucht nur Blender (gleiche Version wie bpy), sonst nichts:
  blender -b landung.blend -P rechnen.py -- ZIEL [--von 1044] [--bis 1164] [--schritt 1] [--proben 32] [--breite 1920] [--nur-pruefen 1]
Fertige Bilder werden übersprungen, Abbrechen schadet also nie. Liegt eine Datei namens STOPP im Zielordner, hört es nach dem laufenden Bild auf."""
import os
import sys
import time

import bpy

arg = sys.argv[sys.argv.index("--") + 1:]


def opt(name, d):
    if name in arg:
        i = arg.index(name); v = arg[i + 1]; del arg[i:i + 2]
        return type(d)(v)
    return d


sc = bpy.context.scene
VON, BIS = opt("--von", sc.frame_start), opt("--bis", sc.frame_end + 1)
SCHRITT, PROBEN, BREITE, NUR = opt("--schritt", 1), opt("--proben", sc.cycles.samples), opt("--breite", sc.render.resolution_x), opt("--nur-pruefen", 0)
ZIEL = os.path.abspath(arg[0])
os.makedirs(ZIEL, exist_ok=True)
pr = bpy.context.preferences.addons["cycles"].preferences
karte = None
for art in ("OPTIX", "CUDA", "HIP", "ONEAPI", "METAL"):
    try:
        pr.compute_device_type = art
        pr.refresh_devices()
    except Exception:
        continue
    da = [d for d in pr.devices if d.type == art]
    if da:
        karte = art
        # nur die stärkste Karte, nicht der kleine Grafikkern im Prozessor
        gut = [d for d in da if "Radeon(TM) Graphics" not in d.name] or da
        for d in pr.devices:
            d.use = d in gut
        print("Grafikkarte:", art, [d.name for d in gut], flush=True)
        break
if karte is None:
    print("KEINE Grafikkarte gefunden", [(d.type, d.name) for d in pr.devices], flush=True)
    sys.exit(3)
if NUR:
    sys.exit(0)
sc.cycles.device = "GPU"
sc.cycles.samples = PROBEN
sc.render.resolution_x, sc.render.resolution_y = BREITE, int(BREITE * 9 / 16) // 2 * 2
for f in range(VON, BIS, SCHRITT):
    p = os.path.join(ZIEL, "b_%05d.exr" % f)
    if os.path.exists(p):
        continue
    if os.path.exists(os.path.join(ZIEL, "STOPP")):
        print("STOPP gefunden, höre auf", flush=True)
        break
    t = time.time()
    sc.frame_set(f)
    sc.render.filepath = p[:-4] + "_neu.exr"          # erst fertig umbenennen: ein Abbruch hinterlässt kein halbes Bild
    bpy.ops.render.render(write_still=True)
    os.replace(sc.render.filepath, p)
    print("Bild %d %.1f s" % (f, time.time() - t), flush=True)
