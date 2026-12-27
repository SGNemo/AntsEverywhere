#!/usr/bin/env python3
"""Meldet Header, die einen std::-Typ benutzen, ohne dessen Standard-Header selbst einzubinden.

Unter Linux bringt ihn oft eine andere Datei mit, unter Windows bricht der Bau dann mit C2039 ab
(so passiert bei PR 507: std::vector in AntRideCam.h).
"""
import re
import sys

from dll_konstanten import ohne_beiwerk

HEADER = {
    "vector": "vector", "string": "string", "function": "functional", "map": "map", "set": "set",
    "unordered_map": "unordered_map", "unordered_set": "unordered_set", "unique_ptr": "memory", "shared_ptr": "memory",
    "array": "array", "atomic": "atomic", "mutex": "mutex", "thread": "thread", "deque": "deque", "optional": "optional",
}


def pruefen(pfad):
    roh = open(pfad, encoding="utf-8").read()
    text, da, gemeldet, treffer = ohne_beiwerk(roh), set(re.findall(r"^\s*#\s*include\s*<(\w+)>", roh, re.M)), set(), []
    for m in re.finditer(r"\bstd::(\w+)\b", text):
        h = HEADER.get(m.group(1))
        if h and h not in da and h not in gemeldet:
            gemeldet.add(h)
            zeile = text.count("\n", 0, m.start()) + 1
            treffer.append(f"{pfad}:{zeile}:1: error: #include <{h}> fehlt für std::{m.group(1)} (C2039 unter Windows)")
    return treffer


if __name__ == "__main__":
    for datei in sys.argv[1:]:
        for t in pruefen(datei):
            print(t)
