#!/usr/bin/env python3
"""Prüfung vor jedem PR: vergleicht einen neuen Stand mit dem alten (main). Läuft in GitHub Actions und lokal.

  pruefen.py kern     --alt DIR --neu DIR   bauen, Dateien, gleicher Seed, Reagenzglas-Start, Tempo
  pruefen.py messen   --stand DIR --out F   die 17 Tests aus dem Ameisen-Doc (antsim abnahme --quick, Seed 1)
  pruefen.py urteil   --alt DIR --neu DIR --alt-tabelle F --neu-tabelle F
                                            Vergleich; verschlechterte Tests werden mit Seed 2 und 3 nachgerechnet
  pruefen.py schluessel --stand DIR         Prüfsumme aller Dateien, von denen das Ergebnis abhängt

DIR = Arbeitskopie des Repos. Exit 0 = in Ordnung, 1 = Fehler. Anleitung: README.md in diesem Ordner.
"""
import argparse, hashlib, os, re, statistics, subprocess, sys, tempfile, time
from pathlib import Path

HINWEIS_PROZENT = 15   # ab hier wird langsameres Rechnen gemeldet
FEHLER_PROZENT = 25    # ab hier schlägt die Prüfung fehl
UNREAL = Path("Unreal/AntsEverywhere")
AUFBAU = UNREAL / "Content/Python/ae_aufbau.py"

fehler, hinweise, zeilen = [], [], []


def lauf(cmd, cwd=None, ok=(0,), zeit=5400):
    print("+", " ".join(map(str, cmd)), flush=True)
    p = subprocess.run([str(c) for c in cmd], cwd=cwd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=zeit, errors="replace")
    if p.returncode not in ok:
        print(p.stdout[-6000:], flush=True)
        raise RuntimeError("%s endet mit Code %d" % (" ".join(map(str, cmd[:3])), p.returncode))
    return p.stdout


def bauen(stand):
    b = Path(stand).resolve() / "SimCore/build"
    if not (b / "antsim").exists():
        lauf(["cmake", "-S", b.parent, "-B", b, "-DCMAKE_BUILD_TYPE=Release"])
        lauf(["cmake", "--build", b, "-j", os.cpu_count() or 2, "--target", "antsim"])
    return b / "antsim"


def schluessel(stand):
    """SimCore ohne Bauordner und Texte: gleiche Prüfsumme heißt gleiche Simulation und gleiche Tests."""
    h = hashlib.sha256()
    wurzel = Path(stand) / "SimCore"
    for f in sorted(p for p in wurzel.rglob("*") if p.is_file() and p.suffix in (".cpp", ".h", ".inc", ".inl", ".txt")
                    and "build" not in p.relative_to(wurzel).parts):
        h.update(str(f.relative_to(wurzel)).encode() + b"\0" + f.read_bytes() + b"\0")
    return h.hexdigest()[:20]


def abschluss(titel):
    text = ["## " + titel, ""] + zeilen + [""]
    text += ["**Fehler:** " + f + "\n" for f in fehler] + ["**Hinweis:** " + h + "\n" for h in hinweise]
    text += ["Alles in Ordnung." if not fehler else "Nicht in Ordnung."]
    text = "\n".join(text) + "\n"
    print("\n" + text)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write(text)
        for art, liste in (("error", fehler), ("warning", hinweise)):
            for x in liste:
                print("::%s::%s" % (art, x.replace("%", "%25").replace("\n", " ")))
    return 1 if fehler else 0


# ---------------------------------------------------------------- Dateien

def version(text):
    m = re.search(r"^VERSION\s*=\s*(\d+)", text, re.M)
    return int(m.group(1)) if m else None


def git(stand, *a):
    p = subprocess.run(["git", "-C", str(stand), *a], text=True, capture_output=True, errors="replace")
    return p.stdout if p.returncode == 0 else ""


def dateien(alt, neu, basis, kopf):
    kaputt = 0
    for f in sorted([*(neu / UNREAL / "Content/Python").glob("*.py"), *(neu / "Tools").rglob("*.py"),
                     *(neu / "SimCore/tools").glob("*.py")]):
        try:
            compile(f.read_bytes(), str(f), "exec")
        except (SyntaxError, ValueError) as e:
            kaputt += 1
            fehler.append("Python-Datei nicht lesbar: %s (%s)" % (f.relative_to(neu), e))
    zeilen.append("- Python-Dateien lesbar: %s" % ("nein" if kaputt else "ja"))

    if (neu / "Tools/Sprache/pruefen.py").exists():
        import importlib.util
        spec = importlib.util.spec_from_file_location("sprache_pruefen", neu / "Tools/Sprache/pruefen.py")
        sprache = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(sprache)
        f, h, paare = sprache.pruefen(neu)
        fehler.extend("Texte Deutsch/Englisch: " + x for x in f)
        if h:
            hinweise.append("%d sichtbare Texte nur auf Deutsch (AE_TEXT/AE_STR/AE_FMT aus AntLang.h nehmen): %s" % (len(h), " | ".join(h[:5])))
        zeilen.append("- Texte Deutsch/Englisch: %d Paare, %d Fehler, %d nur auf Deutsch" % (len(paare), len(f), len(h)))

    quellen = {p.name for p in (neu / "SimCore/src").glob("*.cpp")}
    huellen = {p.name[3:] for p in (neu / UNREAL / "Source/AntSimCore/Private/SimCore").glob("SC_*.cpp")}
    if quellen != huellen:
        fehler.append("SimCore und Unreal-Modul passen nicht zusammen (%s). Abhilfe: python3 SimCore/tools/sync_unreal.py"
                      % ", ".join(sorted("SC_" + n for n in quellen ^ huellen)))
    zeilen.append("- Alle SimCore-Dateien stehen im Unreal-Modul: %s" % ("ja" if quellen == huellen else "nein"))

    gen = neu / "SimCore/tools/gen_save.py"
    if gen.exists():
        r = subprocess.run([sys.executable, str(gen), "--check"], capture_output=True, text=True)
        if r.returncode:
            # Zwei PRs nebeneinander können main veralten lassen, ohne dass einer etwas falsch macht: dann nicht diesen PR anhalten
            gen_alt = alt / "SimCore/tools/gen_save.py"
            schon = gen_alt.exists() and subprocess.run([sys.executable, str(gen_alt), "--check"], capture_output=True).returncode
            if schon:
                zeilen.append("- Hinweis: SaveFields.inl ist schon in main veraltet, bitte mit einchecken (python3 SimCore/tools/gen_save.py)")
            else:
                fehler.append("Spielstand: " + (r.stderr.strip() or r.stdout.strip()))
        zeilen.append("- Alle Felder stehen im Spielstand: %s" % ("nein" if r.returncode else "ja"))

    v_alt, v_neu = (version((s / AUFBAU).read_text(encoding="utf-8")) for s in (alt, neu))
    zeilen.append("- Aufbau-Nummer (ae_aufbau VERSION): %s, vorher %s" % (v_neu, v_alt))
    geaendert = v_neu != v_alt
    if basis and kopf:  # Stand der Abzweigung gegen Kopf des PR: hat der PR selbst die Nummer erhöht?
        v_basis = version(git(neu, "show", "%s:%s" % (basis, AUFBAU)))
        v_kopf = version(git(neu, "show", "%s:%s" % (kopf, AUFBAU)))
        if v_kopf is not None and v_basis != v_kopf and v_kopf <= v_alt:
            fehler.append("Aufbau-Nummer %d ist in main schon vergeben (dort %d). main holen und %d setzen."
                          % (v_kopf, v_alt, v_alt + 1))
    if not geaendert:
        betroffen = [n for n in git(neu, "diff", "--name-only", git(alt, "rev-parse", "HEAD").strip(), "HEAD").splitlines()
                     if n.startswith(str(UNREAL / "Rohdaten")) or re.search(r"Content/Python/ae_.*\.py$", n)]
        if betroffen:
            hinweise.append("Materialien oder Rohdaten geändert, aber VERSION ist gleich geblieben. Soll der PC die Szene neu "
                            "aufbauen, VERSION erhöhen. Betroffen: " + ", ".join(betroffen[:4]))


HART = ("=== SimCore", "=== Ants/Core", "=== Header im Spielmodul")  # ohne Ersatz-Header geprüft: Diese Meldungen stimmen


def unreal_probe(alt, neu):
    """Tools/UeSyntaxCheck auf beiden Ständen; nur neue Meldungen zählen (die Ersatz-Header kennen nicht alles)."""
    def meldungen(stand):
        aus, datei, d = {}, "", lauf(["bash", stand / "Tools/UeSyntaxCheck/check.sh"], ok=(0, 1))
        for z in d.splitlines():
            if z.startswith("==="):
                datei = z
            elif "error:" in z:
                z = z.replace(str(stand), "")
                k = re.sub(r":\d+:\d+:", ":", z)
                aus.setdefault(k, []).append((datei, z))
        return aus
    a, n = meldungen(alt), meldungen(neu)
    neue = [e for k, v in n.items() if len(v) > len(a.get(k, [])) for e in v[len(a.get(k, [])):]]
    neue = [(d, z) for d, z in neue if not d.startswith("=== SC_")]  # fehlende SC_-Dateien meldet schon dateien()
    hart = [z for d, z in neue if d.startswith(HART)]
    weich = [z for d, z in neue if not d.startswith(HART)]
    zeilen.append("- Neue Meldungen der Unreal-Probe: %d sicher, %d zum Ansehen" % (len(hart), len(weich)))
    if hart:
        fehler.append("Unreal würde das nicht bauen: " + " | ".join(hart[:5]))
    if weich:
        hinweise.append("Neue Meldungen der Unreal-Probe (können an den Ersatz-Headern liegen): " + " | ".join(weich[:5]))


# ---------------------------------------------------------------- Rechnen

def pruefsumme(aus):
    m = re.search(r"Prüfsumme\s+([0-9A-F]{8,})", aus)
    if not m:
        raise RuntimeError("antsim run ohne Prüfsumme")
    return m.group(1)


def rechnen(prog, ameisen, stunden, *mehr):
    t = time.monotonic()
    aus = lauf([prog, "run", "--hours", stunden, "--seed", 1, "--ants", ameisen, "--set", "startWorkers=%d" % ameisen,
                *mehr], cwd=tempfile.gettempdir())
    return time.monotonic() - t, pruefsumme(aus)


def tempo(alt, neu):
    """Fünf Paare abwechselnd auf einem Kern (streut weniger), Median der Verhältnisse."""
    paare, summen = [], {}
    for _ in range(5):
        a, summen["alt"] = rechnen(alt, 2000, 0.1, "--serial")
        n, summen["neu"] = rechnen(neu, 2000, 0.1, "--serial")
        paare.append((a, n))
    p = 100.0 * (statistics.median(n / a for a, n in paare) - 1.0)
    zeilen.append("- Rechenzeit mit 2000 Ameisen: %.1f s, vorher %.1f s (%+.0f %%, Median aus 5 Paaren)"
                  % (statistics.median(n for _, n in paare), statistics.median(a for a, _ in paare), p))
    if p > FEHLER_PROZENT:
        fehler.append("Die Simulation rechnet %.0f %% langsamer als main (Grenze %d %%)." % (p, FEHLER_PROZENT))
    elif p > HINWEIS_PROZENT:
        hinweise.append("Die Simulation rechnet %.0f %% langsamer als main." % p)
    gleich = summen["alt"] == summen["neu"] and rechnen(alt, 300, 0.5)[1] == rechnen(neu, 300, 0.5)[1]
    zeilen.append("- Ergebnis bitgleich zu main: %s" % ("ja" if gleich else "nein (bei Verhaltens-PRs gewollt, bei reinen "
                  "Tempo-PRs ein Fehler)"))


def spielstand(prog, neu):
    """Speichern und laden: läuft die Kolonie bitgleich weiter, sind alte Spielstände noch lesbar?"""
    laeufe = [("neu gespeichert", ["--small", "--hours", 0.5]), ("zwei runde Terrarien", ["--hours", 0.05, "--set", "roundGlass=1", "--set", "connectAtStart=1"])]
    laeufe += [("alter Spielstand " + p.name, ["--datei", p, "--hours", 0.2]) for p in sorted((neu / "SimCore/spielstaende").glob("*.antsave"))]
    schlecht = 0
    for name, mehr in laeufe:
        r = subprocess.run([str(x) for x in [prog, "spielstand", *mehr]], capture_output=True, text=True, timeout=900)
        if r.returncode:
            schlecht += 1
            grund = [z for z in r.stdout.splitlines() if z.startswith(("FEHLER", "Unterschied nach"))]
            fehler.append("Spielstand (%s): %s. Hilfe: SimCore/README.md, Abschnitt Spielstand" % (name, "; ".join(grund) or "Absturz"))
    zeilen.append("- Speichern und Laden: %d von %d Fällen gut" % (len(laeufe) - schlecht, len(laeufe)))


def kern(o):
    alt, neu = Path(o.alt).resolve(), Path(o.neu).resolve()
    dateien(alt, neu, o.basis, o.kopf)
    unreal_probe(alt, neu)
    if schluessel(alt) == schluessel(neu):
        zeilen.append("- Simulation unverändert, Rechnen übersprungen")
        return abschluss("Kern und Dateien")
    try:
        prog = bauen(neu)
    except RuntimeError as e:
        fehler.append("Der Simulationskern baut nicht (%s)." % e)
        return abschluss("Kern und Dateien")
    zeilen.append("- Simulationskern baut: ja")
    spielstand(prog, neu)
    summen = {rechnen(prog, 300, 0.5)[1] for _ in range(2)}
    zeilen.append("- Gleicher Seed, gleiches Ergebnis: %s" % ("ja" if len(summen) == 1 else "nein"))
    if len(summen) != 1:
        fehler.append("Gleicher Seed gibt verschiedene Ergebnisse: " + ", ".join(sorted(summen)))
    try:
        lauf([prog, "start", "--seed", 1], cwd=tempfile.gettempdir())
        zeilen.append("- Start im Reagenzglas: in Ordnung")
    except RuntimeError:
        fehler.append("antsim start schlägt fehl (Kolonie kommt nicht richtig aus dem Reagenzglas).")
    tempo(bauen(alt), prog)
    return abschluss("Kern und Dateien")


# ---------------------------------------------------------------- 17 Tests

def tabelle(datei):
    """{Nr: (Name, Ist, Ergebnis)} aus der Tabelle von `antsim abnahme --out`."""
    t = {}
    for z in Path(datei).read_text(encoding="utf-8").splitlines():
        s = [x.strip() for x in z.strip().strip("|").split("|")]
        if len(s) >= 5 and s[0].isdigit():
            erg = [x.strip("* ") for x in s[3:] if x.strip("* ") in ("bestanden", "nicht bestanden", "fehlt")]
            if erg:
                t[int(s[0])] = (s[1], s[3], erg[0])
    if not t:
        raise RuntimeError("keine Testergebnisse in " + str(datei))
    return t


def abnahme(stand, out, seed, tests=None):
    cmd = [bauen(stand), "abnahme", "--quick", "--seed", seed, "--out", Path(out).resolve()]
    if tests:
        cmd += ["--test", ",".join(map(str, tests))]
    lauf(cmd, cwd=tempfile.gettempdir(), ok=(0, 3))  # 3 = mindestens ein Test nicht bestanden
    return tabelle(out)


def urteil(o):
    alt, neu = tabelle(o.alt_tabelle), tabelle(o.neu_tabelle)
    schlechter = [nr for nr, z in alt.items() if z[2] == "bestanden" and neu.get(nr, ("", "", "fehlt"))[2] != "bestanden"]
    stimmen = {}
    if schlechter:  # ein einzelner Seed kann Zufall sein: beide Stände mit zwei weiteren Seeds nachrechnen
        stimmen = {nr: {"alt": 1, "neu": 0} for nr in schlechter}
        with tempfile.TemporaryDirectory() as d:
            for seed in (2, 3):
                for name, stand in (("alt", o.alt), ("neu", o.neu)):
                    e = abnahme(stand, Path(d) / ("%s%d.md" % (name, seed)), seed, schlechter)
                    for nr in schlechter:
                        stimmen[nr][name] += e.get(nr, ("", "", "fehlt"))[2] == "bestanden"
    zeilen.extend(["| Nr | Test | vorher | jetzt | Messwert jetzt |", "|---|---|---|---|---|"])
    for nr in sorted(alt.keys() | neu.keys()):
        a, n = alt.get(nr, ("", "", "fehlt")), neu.get(nr, ("", "", "fehlt"))
        ist = n[1] if len(n[1]) < 160 else n[1][:157] + "..."
        v, j = a[2], n[2]
        if nr in stimmen:
            v, j = "%d von 3 Seeds" % stimmen[nr]["alt"], "**%d von 3 Seeds**" % stimmen[nr]["neu"]
        zeilen.append("| %d | %s | %s | %s | %s |" % (nr, n[0] or a[0], v, j, ist))
    zeilen.append("")
    zeilen.append("Bestanden: %d von %d, vorher %d. Schnelldurchlauf mit Seed 1."
                  % (sum(z[2] == "bestanden" for z in neu.values()), len(neu), sum(z[2] == "bestanden" for z in alt.values())))
    for nr, s in sorted(stimmen.items()):
        text = "Test %d (%s) besteht mit %d statt %d von 3 Seeds." % (nr, alt[nr][0], s["neu"], s["alt"])
        # Mehrheit verloren = echter Rückschritt, sonst Zufall einzelner Nester
        (fehler if s["alt"] >= 2 > s["neu"] else hinweise).append(text)
    if any((Path(o.alt) / f).read_bytes() != (Path(o.neu) / f).read_bytes() for f in
           ("SimCore/cli/Abnahme.cpp", "SimCore/cli/YearValues.h", "SimCore/cli/ForageValues.h")
           if (Path(o.alt) / f).exists() and (Path(o.neu) / f).exists()):
        hinweise.append("Dieser PR ändert die Tests selbst. Bitte prüfen, ob Grenzen oder Versuche zu Recht anders sind.")
    return abschluss("17 Tests aus dem Ameisen-Doc")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("befehl", choices=["kern", "messen", "urteil", "schluessel"])
    for a in ("alt", "neu", "stand", "out", "basis", "kopf", "alt-tabelle", "neu-tabelle"):
        p.add_argument("--" + a)
    o = p.parse_args()
    if o.befehl == "kern":
        return kern(o)
    if o.befehl == "messen":
        e = abnahme(o.stand, o.out, 1)
        print("%d von %d bestanden" % (sum(z[2] == "bestanden" for z in e.values()), len(e)))
        return 0
    if o.befehl == "urteil":
        return urteil(o)
    print(schluessel(o.stand))
    return 0


if __name__ == "__main__":
    sys.exit(main())
