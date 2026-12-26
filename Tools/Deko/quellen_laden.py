# -*- coding: utf-8 -*-
"""Lädt die Foto-Scans der Deko (Poly Haven, CC0) nach quellen/. Aufruf: python3 quellen_laden.py"""
import json
import os
import urllib.request
from concurrent.futures import ThreadPoolExecutor

ASSETS = ["moss_01", "namaqualand_stones_01", "namaqualand_rocks_01", "stone_01", "bark_debris_01",
          "dry_branches_medium_01", "calathea_orbifolia_01", "fern_02", "shrub_sorrel_01", "nettle_plant",
          "weed_plant_02", "anthurium_botany_01"]
# Kachelbare Fotos: Stein (hell, grau) und Erde für die Krümel; dreiseitig projiziert, darum ohne Nähte
# Wiese des Hochzeitsflug-Intros (wiese.py)
WIESE = ["grass_medium_01", "dandelion_01", "weed_plant_02"]
# Biotop (biotop_backen.py, felsfall.py): Felswand am Bach, Felsen, Bäumchen, Gras, Kräuter
BIOTOP = ["rock_face_01", "rock_moss_set_01", "rock_moss_set_02", "pine_sapling_small", "fir_sapling", "grass_medium_01", "grass_medium_02",
          "celandine_01", "dandelion_01", "periwinkle_plant"]
WALD = "mossy_forest"   # Himmel für draussen.py, 4k
SCANS = ["boulder_01", "namaqualand_boulder_03", "dead_tree_trunk_02"]   # Felsen und Stamm, Fotos in 4k
HOEHE = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/rock_face_03/rock_face_03_disp_2k.jpg"   # Relief der Felsen
HIMMEL = "meadow_2"   # Rundum-Foto einer Sommerwiese mit Sonne (HDR)
KACHELN = ["rock_boulder_dry", "rock_08", "brown_mud_03", "rock_face_03"]
ERDE = "farm_soil"    # Krümel des Bodens in 4k (erde_backen.py)
WAND = ["forest_leaves_04", "brown_mud_rocks_01", "rocks_ground_08", "brown_mud_dry", "rocks_ground_03", "excavated_soil_wall"]   # erdwand_backen.py
STREU = ["forest_floor", "leaves_forest_ground", "winter_leaves"]   # streu_backen.py, 8k
UA = {"User-Agent": "asset-fetch/1.0"}
HERE = os.path.dirname(os.path.abspath(__file__))


def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=180).read()


def asset(a, res="2k"):
    files = json.loads(get("https://api.polyhaven.com/files/" + a))
    d = os.path.join(HERE, "quellen", a)
    e = files["gltf"][res]["gltf"]
    jobs = [(e["url"], os.path.join(d, a + ".gltf"))]
    jobs += [(v["url"], os.path.join(d, k)) for k, v in e["include"].items()]
    maske = files.get("Alpha") or files.get("opacity")
    if maske:
        jobs.append((maske[res]["png"]["url"], os.path.join(d, "alpha.png")))
    for url, path in jobs:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        if not os.path.exists(path):
            data = get(url)
            with open(path, "wb") as f:
                f.write(data)
    return a


def kachel(a, res="2k", arten=(("Diffuse", "jpg"), ("nor_gl", "jpg"), ("arm", "jpg"))):
    files = json.loads(get("https://api.polyhaven.com/files/" + a))
    d = os.path.join(HERE, "quellen", a, "textures")
    os.makedirs(d, exist_ok=True)
    for key, endung in arten:
        url = files[key][res][endung]["url"]
        path = os.path.join(d, os.path.basename(url))
        if not os.path.exists(path):
            data = get(url)
            with open(path, "wb") as f:
                f.write(data)
    return a


if __name__ == "__main__":
    with ThreadPoolExecutor(6) as ex:
        for name in ex.map(asset, sorted(set(ASSETS + WIESE + BIOTOP))):
            print("ok", name)
        for name in ex.map(lambda a: asset(a, "4k"), SCANS):
            print("ok", name)
        for name in ex.map(kachel, KACHELN):
            print("ok", name)
    with open(os.path.join(HERE, "quellen", "rock_face_03", "textures", "rock_face_03_disp_2k.jpg"), "wb") as f:
        f.write(get(HOEHE))
    for a in (ERDE, "rock_moss_set_01", "rock_moss_set_02"):    # mehrere Felsen teilen sich ein Foto
        print("ok", kachel(a, "4k"))
    for a in WAND:
        print("ok", kachel(a, "4k", (("Diffuse", "jpg"), ("Displacement", "png"), ("Rough", "jpg"))))
    for a in STREU:
        print("ok", kachel(a, "8k", (("Diffuse", "jpg"), ("Displacement", "jpg"), ("nor_gl", "jpg"))))
    for a, res in ((HIMMEL, "2k"), (WALD, "4k")):
        e = json.loads(get("https://api.polyhaven.com/files/" + a))["hdri"][res]["hdr"]
        with open(os.path.join(HERE, "quellen", a + ".hdr"), "wb") as f:
            f.write(get(e["url"]))
        print("ok", a)
