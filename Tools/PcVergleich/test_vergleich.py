#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Prüft vergleich.py ohne Unreal (Linux): Ein Ersatz-Editor schreibt Messtabellen, der neue Stand ist langsamer."""
import subprocess
import sys
import tempfile
from pathlib import Path

HIER = Path(__file__).resolve().parent
EDITOR = r'''#!/usr/bin/env python3
import os, sys, time, itertools
from pathlib import Path
up = Path(sys.argv[1]).parent
befehl = next(a for a in sys.argv if a.startswith("-ExecCmds="))
neu = "neu" in str(up)
if "py " in befehl:
    for i in range(6):
        (Path(os.environ["AE_BILDER"]) / ("%d.png" % i)).write_bytes(b"png")
    sys.exit()
if (up / "kaputt").exists():
    sys.exit(1)
d = up / "Saved/AntBench"; d.mkdir(parents=True, exist_ok=True)
n = len(list(d.glob("*.md")))
fps = (100.0 + n) * (0.8 if neu else 1.0)
(d / ("bench_%04d.md" % n)).write_text("# Messung\n\n2000 Ameisen, Nest 4242\n\n"
    "| Abschnitt | Bilder | FPS | P95 | Spiel ms | Render ms | GPU ms | Warten ms | Tempo Ø |\n|---|---|---|---|---|---|---|---|---|\n"
    "| Aufwaermen | 9 | 10 | 9 | 9 | 9 | 9 | 0 | 1 |\n"
    "| Normal | 900 | %.1f | 11.0 | 5.0 | 6.0 | 7.%d | 0.1 | 1.0 |\n| Zeitraffer_100 | 900 | %.1f | 20.0 | 5.0 | 6.0 | 7.0 | 9.0 | 100.0 |\n"
    % (fps, n, fps / 2), encoding="utf-8")
'''


def lauf(t, *mehr):
    return subprocess.run([sys.executable, str(HIER / "vergleich.py"), "--alt", str(t / "alt"), "--neu", str(t / "neu"), "--ziel",
                           str(t / "ziel"), "--editor", str(t / "editor"), *mehr], capture_output=True, text=True)


with tempfile.TemporaryDirectory() as d:
    t = Path(d)
    (t / "editor").write_text(EDITOR, encoding="utf-8")
    (t / "editor").chmod(0o755)
    for s in ("alt", "neu"):
        (t / s / "Binaries/Win64").mkdir(parents=True)
        (t / s / "AntsEverywhere.uproject").write_text("{}")
    assert lauf(t).returncode != 0, "ungebauter Stand muss auffallen"
    for s in ("alt", "neu"):
        (t / s / "Binaries/Win64/UnrealEditor-AntsEverywhere.dll").write_text("")
    r = lauf(t)
    assert r.returncode == 0, r.stdout + r.stderr
    md = (t / "ziel/bericht.md").read_text(encoding="utf-8")
    assert "| Normal | FPS | 101.0 | 80.8 | -20 % | schlechter |" in md, md
    assert "| Normal | GPU (ms) | 7.1 | 7.1 | +0 % | gleich |" in md, md
    assert "| 3000 |" in md and "| 4000 |" in md and "Aufwaermen" not in md and "neu/5.png" in md, md
    (t / "neu/kaputt").write_text("")
    r = lauf(t, "--laeufe", "1", "--mehr", "")
    assert r.returncode == 1 and "**Fehler:** neu Lauf 1" in (t / "ziel/bericht.md").read_text(encoding="utf-8"), r.stdout + r.stderr
print("vergleich.py: alle Proben bestanden")
