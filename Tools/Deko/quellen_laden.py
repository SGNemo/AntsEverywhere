# -*- coding: utf-8 -*-
"""Lädt die Foto-Scans der Deko (Poly Haven, CC0) nach quellen/. Aufruf: python3 quellen_laden.py"""
import json
import os
import urllib.request
from concurrent.futures import ThreadPoolExecutor

ASSETS = ["moss_01", "namaqualand_stones_01", "namaqualand_rocks_01", "stone_01", "bark_debris_01",
          "dry_branches_medium_01", "calathea_orbifolia_01", "fern_02", "shrub_sorrel_01", "nettle_plant",
          "weed_plant_02", "anthurium_botany_01"]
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
    if "Alpha" in files:
        jobs.append((files["Alpha"][res]["png"]["url"], os.path.join(d, "alpha.png")))
    for url, path in jobs:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        if not os.path.exists(path):
            data = get(url)
            with open(path, "wb") as f:
                f.write(data)
    return a


if __name__ == "__main__":
    with ThreadPoolExecutor(6) as ex:
        for name in ex.map(asset, ASSETS):
            print("ok", name)
