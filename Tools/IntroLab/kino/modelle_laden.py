# -*- coding: utf-8 -*-
"""Foto-Scans von Poly Haven (CC0) für den Kinofilm: python3 modelle_laden.py AUFLÖSUNG name [name ...] -> quellen/modelle/<name>/"""
import json
import os
import sys
import urllib.request

HIER = os.path.dirname(os.path.abspath(__file__))


def hol(u):
    return urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "kino-quellen/1.0"}), timeout=300).read()


for n in sys.argv[2:]:
    z = os.path.join(HIER, "quellen", "modelle", n)
    f = json.loads(hol("https://api.polyhaven.com/files/" + n))
    r = sys.argv[1] if sys.argv[1] in f["blend"] else sorted(f["blend"])[-1]
    e = f["blend"][r]["blend"]
    for p, u in [(n + ".blend", e["url"])] + [(k, v["url"]) for k, v in e.get("include", {}).items()]:
        q = os.path.join(z, p)
        if not os.path.exists(q):
            os.makedirs(os.path.dirname(q), exist_ok=True)
            open(q, "wb").write(hol(u))
    print(n, r, sorted(f["blend"]))
