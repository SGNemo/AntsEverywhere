#!/usr/bin/env python3
"""Fasst mehrere Tabellen von `antsim abnahme --out f.md` (z. B. je Seed) zu einer zusammen.

    python3 SimCore/tools/abnahme_sammeln.py --out sammel.md seed1.md seed2.md seed3.md

Je Test: wie oft bestanden / nicht bestanden / fehlt, und das Ist mit Spannen. Haben alle Läufe denselben Text bis
auf die Zahlen, steht jede Zahl als "min–max"; sonst stehen die Ist-Texte je Lauf untereinander.
"""
import argparse
import os
import re

NUM = re.compile(r"-?\d+(?:\.\d+)?")


def read_table(path):
    rows = {}
    for line in open(path, encoding="utf-8"):
        if not re.match(r"^\| \d+ \|", line):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 6:
            continue
        nr, test, soll, ist, erg, hinweis = cells[:6]
        rows[int(nr)] = dict(test=test, soll=soll, ist=ist, erg=erg.replace("*", ""), hinweis=hinweis)
    return rows


def fmt(x):
    return ("%.2f" % x).rstrip("0").rstrip(".") if x != int(x) else "%d" % x


def merge_ist(texts):
    skel = [NUM.sub("#", t) for t in texts]
    if any(s != skel[0] for s in skel):
        return "<br>".join("Lauf %d: %s" % (i + 1, t) for i, t in enumerate(texts))
    nums = [[float(n) for n in NUM.findall(t)] for t in texts]
    parts = skel[0].split("#")
    out = parts[0]
    for k in range(len(parts) - 1):
        vals = [n[k] for n in nums]
        lo, hi = min(vals), max(vals)
        out += fmt(lo) if lo == hi else "%s–%s" % (fmt(lo), fmt(hi))
        out += parts[k + 1]
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--title", default="Abnahme über mehrere Läufe")
    ap.add_argument("tables", nargs="+")
    a = ap.parse_args()
    runs = [read_table(p) for p in a.tables]
    nrs = sorted(set().union(*[r.keys() for r in runs]))
    lines = ["# " + a.title, "", "Läufe: " + ", ".join(os.path.basename(p) for p in a.tables), "",
             "| Nr | Test | Soll | bestanden | Ist (Spanne über die Läufe) | Ergebnisse | Hinweis (Lauf 1) |",
             "|---|---|---|---|---|---|---|"]
    total = {"bestanden": 0, "nicht bestanden": 0, "fehlt": 0}
    for nr in nrs:
        rs = [r[nr] for r in runs if nr in r]
        res = [x["erg"] for x in rs]
        ok = sum(1 for e in res if e == "bestanden")
        for e in res:
            if e in total:
                total[e] += 1
        lines.append("| %d | %s | %s | %d / %d | %s | %s | %s |" % (
            nr, rs[0]["test"], rs[0]["soll"], ok, len(rs), merge_ist([x["ist"] for x in rs]),
            ", ".join(res), rs[0]["hinweis"]))
    lines += ["", "Summe über alle Läufe: %d bestanden, %d nicht bestanden, %d fehlt" %
              (total["bestanden"], total["nicht bestanden"], total["fehlt"])]
    open(a.out, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("\n".join(lines[-1:]))


if __name__ == "__main__":
    main()
