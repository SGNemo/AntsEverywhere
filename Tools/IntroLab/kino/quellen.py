# -*- coding: utf-8 -*-
"""Lädt die feinen Vorlagen für den vorgerechneten Film (Poly Haven, CC0): python3 quellen.py"""
import json
import os
import urllib.request

ZIEL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "quellen")
TEX = [("brown_mud_dry", "4k", ("Diffuse", "Displacement", "nor_gl", "Rough"))]


def get(u):
    return urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "asset-fetch/1.0"})).read()


os.makedirs(ZIEL, exist_ok=True)
for a, res, arten in TEX:
    d = json.loads(get("https://api.polyhaven.com/files/" + a))
    for k in arten:
        e = d[k][res]
        fmt = "png" if k == "Displacement" else "jpg"
        p = os.path.join(ZIEL, "%s_%s.%s" % (a, k, fmt))
        if not os.path.exists(p):
            open(p, "wb").write(get(e[fmt]["url"]))
        print(p, os.path.getsize(p))
for name, asset, res in (("himmel", "meadow_2", "4k"), ("forest_slope", "forest_slope", "2k")):   # forest_slope: Hintergrund der Steam-Bilder
    p = os.path.join(ZIEL, name + ".hdr")
    if not os.path.exists(p):
        open(p, "wb").write(get(json.loads(get("https://api.polyhaven.com/files/" + asset))["hdri"][res]["hdr"]["url"]))
    print(p, os.path.getsize(p))
