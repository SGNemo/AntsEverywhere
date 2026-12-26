#!/usr/bin/env python3
"""Meldet statische Mitglieder mit mehreren Namen in einer Deklaration in Klassen mit ..._API.

Windows (MSVC) lehnt den zweiten Namen mit C2487 ab, clang unter Linux nimmt ihn stillschweigend an:
    struct ANTSIM_API X { static constexpr int A = 1, B = 2; };
"""
import re
import sys

KLASSE = re.compile(r"\b(?:struct|class)\s+(\w+_API\s+)?\w+(?:\s+final)?\s*(?::(?!:)[^;{]*)?$")


def ohne_beiwerk(text):
    """Kommentare und Zeichenketten durch Leerzeichen ersetzen, Zeilen bleiben gleich."""
    leer = lambda m: re.sub(r"[^\n]", " ", m.group())
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])+\'', leer, text, flags=re.S)


def mehrere_namen(satz):
    """Steht nach dem Typ ein Komma außerhalb aller Klammern?"""
    satz = re.sub(r"<[^<>]*>", "", satz)
    tiefe = 0
    for z in satz:
        if z in "([{":
            tiefe += 1
        elif z in ")]}":
            tiefe -= 1
        elif z == "," and tiefe == 0:
            return True
    return False


def pruefen(pfad):
    text = ohne_beiwerk(open(pfad, encoding="utf-8").read())
    stapel, anfang, i, treffer = [], 0, 0, []
    while i < len(text):
        z = text[i]
        if z == "{":
            kopf = text[anfang:i].strip()
            m = KLASSE.search(kopf)
            if m:
                stapel.append("dll" if m.group(1) else "klasse")
            elif stapel and stapel[-1] == "dll" and re.match(r"(?:\w+:\s*)?(?:inline\s+)?static\b", kopf) and "(" not in kopf.split("=")[0]:
                tiefe = 0  # Startwert in geschweiften Klammern: gehört zum Satz
                while i < len(text):
                    tiefe += {"{": 1, "}": -1}.get(text[i], 0)
                    i += 1
                    if tiefe == 0:
                        break
                continue
            else:
                stapel.append("block")
            anfang = i + 1
        elif z == "}":
            if stapel:
                stapel.pop()
            anfang = i + 1
        elif z == ";":
            satz = text[anfang:i]
            if stapel and stapel[-1] == "dll" and re.match(r"\s*(?:\w+:\s*)?(?:inline\s+)?static\b", satz) and mehrere_namen(satz):
                zeile = text.count("\n", 0, anfang + len(satz) - len(satz.lstrip())) + 1
                treffer.append(f"{pfad}:{zeile}:1: error: statische Mitglieder einer ..._API-Klasse einzeln deklarieren (C2487 unter Windows)")
            anfang = i + 1
        i += 1
    return treffer


if __name__ == "__main__":
    for datei in sys.argv[1:]:
        for t in pruefen(datei):
            print(t)
