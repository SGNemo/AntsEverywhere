# -*- coding: utf-8 -*-
"""Rechnet eine mit film3d.py --blend gepackte Einstellung auf der Grafikkarte. Braucht nur Blender (gleiche Version wie bpy), sonst nichts:
  blender -b landung.blend -P rechnen.py -- ZIEL [--von 1044] [--bis 1164] [--schritt 1] [--proben 32] [--breite 1920] [--nur-pruefen 1]
          [--schaerfe 0:7.4,90:6.4 --weich 35]     Schärfe-Entfernung (cm) bis zum letzten genannten Bild, danach in --weich Bildern zurück zur gepackten
Liegt neben der .blend eine nachtrag.json ([["nest.blend", ["film/nest_neu", "--bis", "125", ...]], ...]), werden diese Läufe nach dem eigenen angehängt.
Fertige Bilder werden übersprungen, Abbrechen schadet also nie. Liegt eine Datei namens STOPP im Zielordner oder darüber, hört es nach dem laufenden Bild auf."""
import json
import os
import subprocess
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
SCHAERFE, WEICH = opt("--schaerfe", ""), opt("--weich", 35)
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
if SCHAERFE:
    P = [tuple(float(x) for x in t.split(":")) for t in SCHAERFE.split(",")]
    dof, ende, alt = sc.camera.data.dof, P[-1][0], {}
    halbe = [sc.frame_start + .5 * i for i in range(int(2 * (ende + WEICH - sc.frame_start)) + 1)]          # gepackt ist je halbes Bild ein Wert
    for h in halbe:
        sc.frame_set(int(h), subframe=h % 1); alt[h] = dof.focus_distance
    for h in halbe:
        n = next((i for i in range(1, len(P)) if P[i][0] >= h), len(P) - 1)
        (a, x), (b, y) = P[n - 1], P[n]
        k = min(max((h - a) / (b - a), 0), 1); w = min(max((h - ende) / WEICH, 0), 1); w = w * w * (3 - 2 * w)
        dof.focus_distance = (x + (y - x) * k) * (1 - w) + alt[h] * w
        dof.keyframe_insert("focus_distance", frame=h)


def halt():
    return any(os.path.exists(os.path.join(o, "STOPP")) for o in (ZIEL, os.path.dirname(ZIEL)))


for f in range(VON, BIS, SCHRITT):
    p = os.path.join(ZIEL, "b_%05d.exr" % f)
    if os.path.exists(p):
        continue
    if halt():
        print("STOPP gefunden, höre auf", flush=True)
        break
    t = time.time()
    sc.frame_set(f)
    sc.render.filepath = p[:-4] + "_neu.exr"          # erst fertig umbenennen: ein Abbruch hinterlässt kein halbes Bild
    bpy.ops.render.render(write_still=True)
    os.replace(sc.render.filepath, p)
    print("Bild %d %.1f s" % (f, time.time() - t), flush=True)
nach = os.path.join(os.path.dirname(bpy.data.filepath), "nachtrag.json")
if os.path.exists(nach) and not halt():
    liste = json.load(open(nach)); os.replace(nach, nach + ".erledigt")          # erst umbenennen: der Nachtrag selbst hängt nichts mehr an
    for datei, rest in liste:
        subprocess.run([bpy.app.binary_path, "-b", datei, "-P", os.path.abspath(__file__), "--"] + rest, cwd=os.path.dirname(nach))
