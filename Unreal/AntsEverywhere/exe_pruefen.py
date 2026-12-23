# -*- coding: utf-8 -*-
"""Prüft den .exe-Bau, aufgerufen von exe_bauen.bat (geht auch einzeln, mit jedem Python 3):
  exe_pruefen.py vorher             ist die Szene zum Code-Stand aufgebaut? Sonst käme eine alte Szene in die .exe
  exe_pruefen.py nachher <Ordner>   ist im fertigen Ordner alles da, was das Spiel braucht?
Ende mit 0 = in Ordnung, 1 = Fehler."""
import re
import sys
from pathlib import Path

PROJEKT = Path(__file__).resolve().parent


def zahl(pfad, muster):
    try:
        m = re.search(muster, pfad.read_text(encoding="utf-8", errors="replace"), re.M)
    except OSError:
        return 0
    return int(m.group(1)) if m else 0


def vorher(projekt):
    fehler = []
    soll = zahl(projekt / "Content/Python/ae_aufbau.py", r"^VERSION = (\d+)")
    ist = zahl(projekt / "Saved/AntsEverywhere_aufgebaut.txt", r"^(\d+)")
    if ist < soll:
        fehler.append("Die Szene ist veraltet (aufgebaut: %d, noetig: %d). Bitte das Projekt einmal in Unreal oeffnen, "
                      "warten bis 'Die Szene ist aufgebaut' kommt, Unreal schliessen und neu bauen." % (ist, soll))
    if not (projekt / "Content/AntsEverywhere/Terrarium.umap").is_file():
        fehler.append("Content/AntsEverywhere/Terrarium.umap fehlt: Projekt einmal in Unreal oeffnen.")
    return fehler


def nachher(projekt, ziel):
    fehler = []
    spiel = ziel / "Windows"
    if not (spiel / "AntsEverywhere.exe").is_file():
        return ["AntsEverywhere.exe fehlt in %s" % spiel]
    paks = spiel / "AntsEverywhere/Content/Paks"
    for endung in (".pak", ".ucas", ".utoc"):
        if not any(p.stat().st_size > 0 for p in paks.glob("*" + endung)):
            fehler.append("Spieldaten fehlen: keine %s in %s" % (endung, paks))
    # Jedes Material, jede Textur, jeder Klang muss gekocht sein. Neuere Unreal-Fassungen legen Gekochtes
    # teils nicht mehr als Dateien ab; dann ist hier nichts zu vergleichen.
    gekocht = projekt / "Saved/Cooked/Windows/AntsEverywhere/Content/AntsEverywhere"
    quelle = projekt / "Content/AntsEverywhere"
    def namen(ordner):
        return {p.relative_to(ordner).with_suffix("").as_posix().lower()
                for p in ordner.rglob("*") if p.suffix in (".uasset", ".umap")}
    if gekocht.is_dir() and namen(gekocht):
        fehlt = sorted(namen(quelle) - namen(gekocht))
        if fehlt:
            fehler.append("%d Dateien wurden nicht mitgebaut: %s" % (len(fehlt), ", ".join(fehlt[:12])))
    else:
        print("Hinweis: gekochte Dateien liegen nicht einzeln vor, Vollstaendigkeit nur im Spiel pruefbar")
    groesse = sum(p.stat().st_size for p in spiel.rglob("*") if p.is_file())
    print("Groesse des Spiels: %.2f GB" % (groesse / 1e9))
    return fehler


def main(args):
    if args[:1] == ["vorher"]:
        fehler = vorher(PROJEKT)
    elif args[:1] == ["nachher"] and len(args) == 2:
        fehler = nachher(PROJEKT, Path(args[1]))
    else:
        print(__doc__)
        return 1
    for f in fehler:
        print("FEHLER: " + f)
    if not fehler:
        print("Pruefung in Ordnung")
    return 1 if fehler else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
