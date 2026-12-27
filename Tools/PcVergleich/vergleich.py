#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Vorher/Nachher-Vergleich auf dem PC: misst zwei fertig gebaute Projektordner abwechselnd mit ant.bench,
macht von beiden dieselben Bilder und schreibt bericht.md und bericht.html.

  vergleich.py --alt E:\\...\\backup\\Unreal\\AntsEverywhere --neu G:\\Projekte\\AntsEverywhere-Unreal\\Unreal\\AntsEverywhere
               --ziel G:\\Projekte\\AntsEverywhere-Unreal\\_lokal\\Vergleich [--engine G:\\UnrealEngine\\UE_5.9] [--ameisen 2000]
               [--laeufe 3] [--mehr 3000,4000] [--ohne-bilder] [--probe]

Python ohne Installation: <Engine>\\Engine\\Binaries\\ThirdParty\\Python3\\Win64\\python.exe
Baut nichts. Beendet nur Prozesse, die es selbst gestartet hat. Läuft schon ein Unreal, bricht es ab.
"""
import argparse
import html
import os
import re
import statistics
import subprocess
import sys
import time
from pathlib import Path

HIER = Path(__file__).resolve().parent
UNSICHER = 4.0  # Prozent: kleinere Unterschiede sind auf dem PC nicht sicher (Erfahrung aus den Messrunden)
# Spalten aus der Tabelle von ant.bench: Name dort, Name im Bericht, größer ist besser
WERTE = [("FPS", "FPS", True), ("P95", "95 % der Bilder unter (ms)", False), ("Tempo Ø", "Zeitraffer erreicht", True),
         ("Spiel ms", "Spiel (ms)", False), ("Render ms", "Render (ms)", False), ("GPU ms", "GPU (ms)", False),
         ("Warten ms", "Warten auf Simulation (ms)", False)]


def projekt(ordner):
    p = Path(ordner)
    u = p if p.suffix == ".uproject" else next(iter(sorted(p.glob("*.uproject"))), None)
    if not u or not u.exists():
        sys.exit("Keine .uproject in %s" % ordner)
    if not list((u.parent / "Binaries").rglob("*AntsEverywhere*.dll")):
        sys.exit("%s ist nicht gebaut (Binaries fehlen)" % u.parent)
    return u


def unreal_laeuft():
    if os.name != "nt":
        return False
    aus = subprocess.run(["tasklist", "/FO", "CSV", "/NH"], capture_output=True, text=True, errors="replace").stdout
    return "UnrealEditor" in aus


def starten(editor, up, befehl, log, minuten, umgebung=None):
    """Ein Lauf ohne sichtbares Fenster; nach Ablauf der Zeit wird genau dieser Prozess samt Kindern beendet."""
    cmd = '"%s" "%s" -game -RenderOffScreen -ResX=1920 -ResY=1080 -nosplash -unattended -OhneMenue -abslog="%s" ' \
          '-ExecCmds="%s"' % (editor, up, log, befehl)
    print("+", cmd, flush=True)
    p = subprocess.Popen(cmd if os.name == "nt" else ["sh", "-c", cmd], env=dict(os.environ, **(umgebung or {})))
    try:
        p.wait(timeout=minuten * 60)
    except (subprocess.TimeoutExpired, KeyboardInterrupt) as e:
        if os.name == "nt":
            subprocess.run(["taskkill", "/PID", str(p.pid), "/T", "/F"], capture_output=True)
        else:
            p.kill()
        p.wait()
        if isinstance(e, KeyboardInterrupt):
            raise
        raise RuntimeError("Lauf nach %d Minuten abgebrochen, Log: %s" % (minuten, log))


def zahl(s):
    m = re.match(r"\s*(-?\d+(?:\.\d+)?)", s)
    return float(m.group(1)) if m else None


def tabelle(md):
    """{Abschnitt: {Spalte: Wert}} aus einer bench_*.md."""
    aus, kopf = {}, None
    for z in Path(md).read_text(encoding="utf-8").splitlines():
        if not z.startswith("|"):
            kopf = None
            continue
        s = [x.strip() for x in z.strip().strip("|").split("|")]
        if s[0] == "Abschnitt":
            kopf = s
        elif kopf and not set(s[0]) <= {"-", ":"}:
            aus[s[0]] = {k: zahl(v) for k, v in zip(kopf, s)}
    if not aus:
        raise RuntimeError("keine Messwerte in %s" % md)
    return aus


def messen(editor, up, ameisen, log):
    ordner = up.parent / "Saved/AntBench"
    vorher = set(ordner.glob("bench_*.md"))
    starten(editor, up, "ant.bench %d quit" % ameisen, log, 12)
    neu = sorted(set(ordner.glob("bench_*.md")) - vorher)
    if not neu:
        raise RuntimeError("ant.bench hat kein Ergebnis geschrieben, Log: %s" % log)
    return tabelle(neu[-1])


def zusammen(laeufe, abschnitt, spalte):
    v = [l[abschnitt][spalte] for l in laeufe if l.get(abschnitt, {}).get(spalte) is not None]
    return (statistics.median(v), min(v), max(v)) if v else None


def urteil(a, n, groesser_besser):
    """Unterschied in Prozent und ein Wort. Sicher nur, wenn er über der Messgrenze liegt und sich die Läufe nicht überlappen."""
    if a[0] == 0:
        return "", ""
    p = 100.0 * (n[0] / a[0] - 1.0)
    getrennt = n[1] > a[2] or n[2] < a[1]
    if abs(p) < UNSICHER or not getrennt:
        return "%+.0f %%" % p, "gleich"
    return "%+.0f %%" % p, "besser" if (p > 0) == groesser_besser else "schlechter"


def bericht(ziel, alt, neu, einzeln, bilder, fehler, o):
    kopf = "Je Stand %d Läufe mit %d Ameisen, abwechselnd gemessen. Werte sind der Median. „gleich“ heißt: weniger als " \
           "%d %% Unterschied, oder die Läufe überlappen sich." % (o.laeufe, o.ameisen, UNSICHER)
    zeilen = []
    abschnitte = [x for x in (neu[0] if neu else {}) if x != "Aufwaermen"]
    for ab in abschnitte:
        for spalte, name, besser in WERTE:
            if spalte == "Tempo Ø" and "eitraffer" not in ab and "100" not in ab:
                continue
            a, n = zusammen(alt, ab, spalte), zusammen(neu, ab, spalte)
            if a and n and (max(a[0], n[0]) >= 1.0 or spalte == "FPS"):  # unter 1 ms lohnt der Vergleich nicht
                p, w = urteil(a, n, besser)
                zeilen.append((ab.replace("_", " "), name, "%.1f" % a[0], "%.1f" % n[0], p, w))
    auffaellig = [z for z in zeilen if z[5] in ("besser", "schlechter")]
    md = ["# Vorher/Nachher-Vergleich", "", "Alt: %s  " % o.alt, "Neu: %s" % o.neu, "", kopf, ""]
    md += ["**Fehler:** %s\n" % f for f in fehler]
    titel = ("Abschnitt", "Wert", "vorher", "nachher", "Unterschied", "Urteil")

    def md_tab(t, z):
        return ["| " + " | ".join(t) + " |", "|" + "---|" * len(t)] + ["| " + " | ".join(x) + " |" for x in z] + [""]
    md += ["## Was sich geändert hat", ""] + (md_tab(titel, auffaellig) if auffaellig else ["Kein sicherer Unterschied.", ""])
    if einzeln:
        md += ["## Mehr Ameisen (neuer Stand, je ein Lauf)", ""]
        md += md_tab(("Ameisen", "FPS normal", "FPS Zoomen", "FPS bei 100×", "erreichtes Tempo bei 100×"),
                     [(str(k), *("%.0f" % (t.get(ab, {}).get(sp) or 0) for ab, sp in
                                 (("Normal", "FPS"), ("Zoomen", "FPS"), ("Zeitraffer_100", "FPS"), ("Zeitraffer_100", "Tempo Ø"))))
                      for k, t in sorted(einzeln.items())])
    if bilder:
        md += ["## Bilder", "", "Links alt, rechts neu. Die Ameisen stehen nie ganz gleich, das ist normal.", ""]
        md += md_tab(("Bild", "alt", "neu"), [(b, "![alt](alt/%s)" % b, "![neu](neu/%s)" % b) for b in bilder])
    md += ["## Alle Werte", ""] + md_tab(titel, zeilen)
    (ziel / "bericht.md").write_text("\n".join(md), encoding="utf-8")

    def h_tab(t, z):
        return "<table><tr>%s</tr>%s</table>" % ("".join("<th>%s</th>" % html.escape(x) for x in t), "".join(
            '<tr class="%s">%s</tr>' % (x[-1], "".join("<td>%s</td>" % html.escape(y) for y in x)) for x in z))
    h = ["<!doctype html><meta charset=utf-8><title>Vorher/Nachher</title><style>body{font:16px system-ui;margin:2em auto;"
         "max-width:1500px;padding:0 1em}table{border-collapse:collapse}td,th{padding:.3em .8em;border-bottom:1px solid #ccc;"
         "text-align:left}.besser td:last-child{color:#0a7a2f;font-weight:600}.schlechter td:last-child{color:#b3261e;"
         "font-weight:600}.paar{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:1em 0}img{width:100%}</style>",
         "<h1>Vorher/Nachher-Vergleich</h1><p>%s</p>" % html.escape(kopf)]
    h += ["<p><b>Fehler:</b> %s</p>" % html.escape(f) for f in fehler]
    h += ["<h2>Was sich geändert hat</h2>", h_tab(titel, auffaellig) if auffaellig else "<p>Kein sicherer Unterschied.</p>"]
    if bilder:
        h.append("<h2>Bilder (links alt, rechts neu)</h2>")
        h += ['<h3>%s</h3><div class=paar><img src="alt/%s"><img src="neu/%s"></div>' % (b[:-4], b, b) for b in bilder]
    h += ["<h2>Alle Werte</h2>", h_tab(titel, zeilen)]
    (ziel / "bericht.html").write_text("\n".join(h), encoding="utf-8")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--alt", required=True)
    p.add_argument("--neu", required=True)
    p.add_argument("--ziel", required=True)
    p.add_argument("--engine", default=r"G:\UnrealEngine\UE_5.9")
    p.add_argument("--editor", help="Pfad zu UnrealEditor.exe (sonst aus --engine)")
    p.add_argument("--ameisen", type=int, default=2000)
    p.add_argument("--laeufe", type=int, default=3)
    p.add_argument("--mehr", default="3000,4000", help="weitere Ameisenzahlen, nur neuer Stand, je ein Lauf; leer = keine")
    p.add_argument("--ohne-bilder", action="store_true")
    p.add_argument("--probe", action="store_true", help="nur prüfen, ob alles da ist")
    o = p.parse_args()
    ups = {"alt": projekt(o.alt), "neu": projekt(o.neu)}
    editor = Path(o.editor) if o.editor else Path(o.engine) / "Engine/Binaries/Win64/UnrealEditor.exe"
    if not editor.exists():
        sys.exit("Unreal nicht gefunden: %s" % editor)
    if unreal_laeuft():
        sys.exit("Es läuft schon ein Unreal. Bitte erst schließen (dieses Skript beendet es nicht).")
    mehr = [int(x) for x in o.mehr.split(",") if x.strip()]
    minuten = (2 * o.laeufe + len(mehr)) * 4 + (0 if o.ohne_bilder else 4)
    print("Alles da. Dauer grob %d Minuten." % minuten)
    if o.probe:
        return 0
    ziel = Path(o.ziel).resolve()
    ziel.mkdir(parents=True, exist_ok=True)
    werte, einzeln, fehler, start = {"alt": [], "neu": []}, {}, [], time.time()

    def versuch(name, f):
        try:
            return f()
        except (RuntimeError, OSError) as e:
            fehler.append("%s: %s" % (name, e))
            print("FEHLER", name, e, flush=True)
            return None
    for i in range(o.laeufe):
        for s in (("alt", "neu") if i % 2 == 0 else ("neu", "alt")):  # Reihenfolge wechseln: Erwärmung trifft beide gleich
            t = versuch("%s Lauf %d" % (s, i + 1), lambda: messen(editor, ups[s], o.ameisen, ziel / ("%s_%d.log" % (s, i + 1))))
            if t:
                werte[s].append(t)
    for n in mehr:
        t = versuch("%d Ameisen" % n, lambda: messen(editor, ups["neu"], n, ziel / ("neu_%d_ameisen.log" % n)))
        if t:
            einzeln[n] = t
    bilder = []
    if not o.ohne_bilder:
        for s in ("alt", "neu"):
            (ziel / s).mkdir(exist_ok=True)
            for b in (ziel / s).glob("*.png"):
                b.unlink()  # Bilder eines früheren Vergleichs im selben Zielordner
            versuch("Bilder " + s, lambda: starten(editor, ups[s], "py %s" % (HIER / "bilder.py").as_posix(),
                                                  ziel / ("%s_bilder.log" % s), 8, {"AE_BILDER": str(ziel / s)}))
        bilder = sorted({b.name for b in (ziel / "alt").glob("*.png")} & {b.name for b in (ziel / "neu").glob("*.png")})
        if len(bilder) < 6:
            fehler.append("Nur %d von 6 Bildpaaren vorhanden, siehe *_bilder.log" % len(bilder))
    bericht(ziel, werte["alt"], werte["neu"], einzeln, bilder, fehler, o)
    print("Fertig nach %.0f Minuten: %s" % ((time.time() - start) / 60, ziel / "bericht.html"))
    return 1 if fehler else 0


if __name__ == "__main__":
    sys.exit(main())
