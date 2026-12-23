#!/usr/bin/env python3
"""Prüft die zweisprachigen Texte im Unreal-Spielmodul (AntLang.h). Aufruf: Tools/Sprache/pruefen.py [Repo] [--liste]

FEHLER  AE_TEXT/AE_STR/AE_FMT, deren Platzhalter (%d, %s ...) oder Zeilenumbrüche nicht zusammenpassen, oder Englisch fehlt
HINWEIS sichtbarer Text, der nur auf Deutsch im Code steht (TEXT("...") mit Umlaut oder mehreren Wörtern)
--liste zeigt alle Textpaare zum Gegenlesen. Exit 1 nur bei FEHLER.
Texte, die absichtlich deutsch bleiben, bekommen in ihrer Zeile oder der davor den Kommentar "nur Konsole".
"""
import re, sys
from pathlib import Path

LIT = r'"(?:[^"\\]|\\.)*"'
MEHR = LIT + r'(?:\s*' + LIT + r')*'
PAAR = re.compile(r'\bAE_(TEXT|STR|FMT)\(\s*(%s)\s*,\s*(%s)' % (MEHR, MEHR))
AUFRUF = re.compile(r'(?<!define )\bAE_(TEXT|STR|FMT)\(')
EINZEL = re.compile(r'\bTEXT\(\s*(%s)\s*\)' % MEHR)
PLATZ = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:l|ll|h)?[a-zA-Z%]')


def inhalt(s):
    return "".join(x[1:-1] for x in re.findall(LIT, s))


def pruefen(repo):
    """(fehler, hinweise, paare) als Listen von Texten"""
    fehler, hinweise, paare = [], [], []
    quelle = Path(repo) / "Unreal/AntsEverywhere/Source/AntsEverywhere"
    for p in sorted(quelle.rglob("*.cpp")) + sorted(quelle.rglob("*.h")):
        if p.name in ("AntLang.h", "AntConsole.cpp", "AntBench.cpp"):
            continue
        s = p.read_text(encoding="utf-8", errors="replace")
        ort = lambda i: "%s:%d" % (p.name, s.count("\n", 0, i) + 1)
        gefunden = set()
        for m in PAAR.finditer(s):
            gefunden.add(m.start())
            de, en = inhalt(m[2]), inhalt(m[3])
            paare.append("%s\n  DE %s\n  EN %s" % (ort(m.start()), de, en))
            if de and not en:
                fehler.append("%s: Englisch fehlt: %s" % (ort(m.start()), de[:60]))
            elif PLATZ.findall(de) != PLATZ.findall(en) and m[1] == "FMT":
                fehler.append("%s: Platzhalter verschieden: %s | %s" % (ort(m.start()), PLATZ.findall(de), PLATZ.findall(en)))
            elif de.count("\\n") != en.count("\\n"):
                fehler.append("%s: Zeilenumbrüche verschieden: %s" % (ort(m.start()), de[:60]))
        for m in AUFRUF.finditer(s):
            if m.start() not in gefunden:
                fehler.append("%s: AE_%s braucht zwei Texte in Anführungszeichen" % (ort(m.start()), m[1]))
        for m in EINZEL.finditer(s):
            t = inhalt(m[1])
            if t == "Lasius niger":
                continue
            ohne = re.sub(r'\\.|%[-+ #0-9.]*[a-zA-Z%]', " ", t)
            if not (re.search("[äöüßÄÖÜ]", ohne) or re.search(r'[A-Za-zäöüß]{3,}[,:.]? +[A-Za-zäöüß]{2,}', ohne)):
                continue
            anfang = max(s.rfind(c, 0, m.start()) for c in ";{}")
            davor = s[anfang + 1:m.start()]
            zeilen = s[:m.start()].split("\n")[-2:]
            if re.search(r'UE_LOG|ConsoleVariable|AutoConsole|AntLang::Pick', s[max(0, anfang - 200):anfang + 1].split(";")[-1] + davor) \
                    or "nur Konsole" in "".join(zeilen) + s[m.end():].split("\n")[0] + s[m.start():m.end()].split("\n")[0]:
                continue
            hinweise.append("%s: %s" % (ort(m.start()), t[:70]))
    return fehler, hinweise, paare


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if a != "--liste"]
    f, h, paare = pruefen(args[0] if args else Path(__file__).resolve().parents[2])
    if "--liste" in sys.argv:
        print("\n".join(paare))
    for x in f:
        print("FEHLER ", x)
    for x in h:
        print("HINWEIS", x)
    print("%d Textpaare, %d Fehler, %d Hinweise" % (len(paare), len(f), len(h)))
    sys.exit(1 if f else 0)
