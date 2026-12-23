#!/usr/bin/env python3
"""Die Musik des Spiels: vier ruhige Stücke und ein schneller Walzer für den Film, eigens für das Spiel geschrieben (Noten stehen unten in dieser Datei).

    python3 Tools/TonLab/musik.py KLANGBANK.sf2 [ZIEL] [stück ...]

KLANGBANK: MuseScore_General_Full.sf2 (MIT-Lizenz, siehe Rohdaten/Ton/LIZENZEN.md), aus dem Ubuntu/Debian-Paket
    apt-get download musescore-general-soundfont-lossless && dpkg -x musescore-general-*.deb bank
Braucht fluidsynth sowie numpy, scipy, soundfile, mido aus pip.

Klang: weiches Klavier (oben abgedämpft wie mit Filz), leise Streicher, wenig Harfe, viel Raum. Keine Loops:
das Spiel lässt zwischen zwei Stücken Stille (Private/Ton/Core/TonRegie).
"""
import os
import subprocess
import sys
import tempfile

import mido
import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt, sosfiltfilt

SR = 48000
HIER = os.path.dirname(os.path.abspath(__file__))
ZIEL = os.path.join(HIER, "..", "..", "Unreal", "AntsEverywhere", "Rohdaten", "Ton")
TPB = 480
KLAVIER, STREICHER, HARFE, FLAECHE, GEIGEN, ZUPF, BASS, HORN, FLOETE, GLOCKEN, PAUKE, BECKEN = range(12)
GETRETEN = (KLAVIER, HARFE)
SCHLAG = (KLAVIER, HARFE, ZUPF, BASS, GLOCKEN, PAUKE, BECKEN)  # klingen von selbst aus, keine Schweller
PROGRAMM = {KLAVIER: (8, 0), STREICHER: (0, 49), HARFE: (0, 46), FLAECHE: (0, 89),
            GEIGEN: (20, 48), ZUPF: (0, 45), BASS: (50, 45), HORN: (0, 60), FLOETE: (0, 73), GLOCKEN: (0, 9), PAUKE: (0, 47), BECKEN: (128, 48)}  # Bank, Programm

TON = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "h": 11}


def nr(s):
    """'f#4' -> MIDI-Nummer (c4 = 60, h = deutsches H)."""
    k = TON[s[0]]
    s = s[1:]
    while s[0] in "#b":
        k += 1 if s[0] == "#" else -1
        s = s[1:]
    return 12 * (int(s) + 1) + k


class Stueck:
    """Sammelt Töne in Schlägen; tempo in Schlägen je Minute, am Ende langsamer werdend."""

    def __init__(self, tempo, seed, takt=4):
        self.tempo, self.takt = tempo, takt
        self.rng = np.random.default_rng(seed)
        self.noten = []   # (Schlag, Länge, Stimme, Ton, Stärke)
        self.pedal = []   # Schläge, an denen neu getreten wird
        self.laut = []    # (Schlag, Wert) Schweller der Streicher
        self.ende = 0.0
        self.frei = 0.010   # s, wie ungenau gespielt wird
        self.mischung = MISCHUNG
        self.pegel = -24.0  # dB

    def ton(self, schlag, laenge, stimme, note, staerke):
        self.noten.append((schlag, laenge, stimme, nr(note) if isinstance(note, str) else note, staerke))
        self.ende = max(self.ende, schlag + laenge)

    def begleitung(self, takt, toene, muster, staerke=34):
        """Gebrochener Akkord: muster = [(Schlag, Index in toene), ...]"""
        a = takt * self.takt
        self.pedal.append(a)
        for s, i in muster:
            if i < len(toene):
                betont = 5 if s == 0 else -2 * (s % 1 > 0)
                self.ton(a + s, self.takt - s, KLAVIER, toene[i], staerke + betont)

    def melodie(self, takt, text, staerke=50, stimme=KLAVIER):
        """'d5:2 -:1 a4:1' = Ton:Schläge, - = Pause; läuft über Taktgrenzen weiter."""
        s = takt * self.takt
        for teil in text.split():
            n, d = teil.split(":")
            d = float(d)
            if n != "-":
                h = (nr(n) - 72) * 0.35  # nach oben minimal kräftiger
                self.ton(s, d, stimme, n, staerke + h)
            s += d

    def flaeche(self, takt, takte, toene, stimme=STREICHER, staerke=46):
        for t in toene:
            self.ton(takt * self.takt, takte * self.takt - 0.05, stimme, t, staerke)

    def schweller(self, punkte):
        self.laut += [(t * self.takt, v) for t, v in punkte]

    def zeit(self, schlag):
        """Sekunden: freies Tempo (atmet über acht Takte), letzte acht Schläge ruhiger."""
        g = np.arange(0, self.ende + 9, 0.05)
        t = self.tempo * (1 + 0.025 * np.sin(2 * np.pi * g / (8 * self.takt)))
        t *= 1 - 0.28 * np.clip((g - (self.ende - 10)) / 8, 0, 1)
        sek = np.concatenate([[0], np.cumsum(0.05 * 60 / t)])
        return np.interp(schlag, np.append(g, g[-1] + 0.05), sek)

    def midi(self, stimme, pfad):
        ev = []
        kanal = 9 if stimme == BECKEN else 0  # Kanal 10 ist Schlagzeug
        v = self.zeit
        for schlag, l, st, n, vel in self.noten:
            if st != stimme:
                continue
            frei = self.rng.normal(0, self.frei) if stimme in SCHLAG else self.rng.uniform(0, 3 * self.frei)
            a = max(0, v(schlag) + 0.05 + frei)
            b = max(a + 0.1, v(schlag + l * 0.98) + 0.05)
            ev.append((a, 2, mido.Message("note_on", note=n, velocity=int(np.clip(vel + self.rng.normal(0, 2.2), 12, 118)), channel=kanal)))
            ev.append((b, 0, mido.Message("note_off", note=n, channel=kanal)))
        if not ev:
            return False
        if stimme in GETRETEN:
            for p in sorted(set(self.pedal)):
                t = v(p) + 0.05
                ev.append((max(0, t - 0.02), 1, mido.Message("control_change", control=64, value=0, channel=0)))
                ev.append((t + 0.07, 1, mido.Message("control_change", control=64, value=110, channel=0)))
        elif self.laut and stimme not in SCHLAG:
            pk = sorted(self.laut)
            for s in np.arange(0, self.ende, 0.25):
                w = np.interp(s, [p[0] for p in pk], [p[1] for p in pk])
                ev.append((v(s), 1, mido.Message("control_change", control=11, value=int(np.clip(w, 1, 127)), channel=0)))
        ev.sort(key=lambda e: (e[0], e[1]))
        mid = mido.MidiFile(ticks_per_beat=TPB)
        tr = mido.MidiTrack()
        mid.tracks.append(tr)
        bank, prog = PROGRAMM[stimme]
        if kanal == 0:
            tr.append(mido.Message("control_change", control=0, value=bank, channel=0))
        tr.append(mido.Message("program_change", program=prog, channel=kanal))
        je = TPB / 0.5  # 120 Schläge/min im MIDI: die Zeiten sind schon ausgerechnet
        jetzt = 0
        for a, _, m in ev:
            k = int(round(a * je))
            tr.append(m.copy(time=max(0, k - jetzt)))
            jetzt = max(jetzt, k)
        mid.save(pfad)
        return True


MISCHUNG = {KLAVIER: (0.0, 0.30, 3200), STREICHER: (-3.0, 0.45, 3800), HARFE: (-3.0, 0.55, 5000), FLAECHE: (-13.0, 0.4, 1800)}  # dB, Hall, Höhen bis


# ------------------------------------------------------------------------------------------------ Die Stücke

RUHIG = [(0, 0), (1, 1), (2, 2), (3, 3)]
WELLE = [(0, 0), (0.5, 1), (1, 2), (1.5, 3), (2.5, 2), (3, 1)]


def erde():
    """Tag 1: D-Dur mit lydischem Gis, ruhige Wellen, einfache Melodie, die sich langsam öffnet."""
    s = Stueck(58, 1)
    A = [["d2", "a2", "f#3", "a3"], ["g2", "d3", "f#3", "h3"], ["h1", "f#2", "d3", "a3"], ["g2", "d3", "a3", "h3"]]
    B = [["e2", "h2", "g3", "d4"], ["f#2", "c#3", "a3", "e4"], ["g2", "d3", "h3", "f#4"], ["a2", "e3", "h3", "d4"]]
    C = [["d2", "a2", "e3", "f#3"], ["e2", "h2", "g#3", "d4"], ["g2", "d3", "f#3", "h3"], ["a1", "e2", "a2", "e3"]]
    folge = [A, A, B, A, C, B, A]
    for i, teil in enumerate(folge):
        for k, akk in enumerate(teil):
            s.begleitung(4 * i + k, akk, RUHIG if i in (0, 6) else WELLE, 33 if i else 30)
    s.melodie(4, "f#5:3 e5:1 d5:4 -:1 a4:1 d5:1 e5:1 d5:4")
    s.melodie(8, "g5:2 f#5:1 e5:1 c#5:3 e5:1 d5:2 f#5:2 e5:4", 53)
    s.melodie(12, "f#5:3 a5:1 h5:4 -:1 a5:1 f#5:1 e5:1 d5:4", 52)
    s.melodie(16, "a5:4 g#5:2 e5:2 f#5:3 d5:1 e5:4", 54)
    s.melodie(20, "h4:2 d5:2 c#5:3 a4:1 h4:2 d5:2 e5:2 d5:2", 48)
    s.melodie(24, "f#5:4 -:2 d5:2 a4:4 -:4", 42)
    streicher = {8: "e3 h3 g4", 9: "f#3 c#4 a4", 10: "g3 d4 h4", 11: "a3 e4 h4", 12: "d3 a3 f#4", 13: "g3 h3 f#4", 14: "h2 f#3 d4", 15: "g2 d3 h3",
                 16: "d3 a3 e4", 17: "e3 h3 g#4", 18: "g3 d4 f#4", 19: "a2 e3 c#4", 20: "e3 h3 g4", 21: "f#3 c#4 a4", 22: "g3 d4 h4", 23: "a3 e4 d4", 24: "d3 a3 f#4", 25: "g2 d3 h3"}
    for t, x in streicher.items():
        s.flaeche(t, 1, x.split(), staerke=42)
    # Fülle: tiefe Celli und ein warmer Teppich tragen, der Bass zupft einen ruhigen Puls
    for i, akk in enumerate([a for teil in folge for a in teil]):
        a, k = 4 * i, float(np.interp(i, [0, 4, 12, 18, 24, 27], [22, 32, 42, 46, 40, 28]))
        tief = nr(akk[0])
        s.flaeche(i, 1, [nr(akk[1]), nr(akk[2]), nr(akk[3])], FLAECHE, 60)
        s.ton(a, 3.95, STREICHER, tief + 12 if tief < 36 else tief, 44)
        if i >= 2:
            s.ton(a, 2.4, BASS, tief, k + 14)
            if i % 28 < 26:
                s.ton(a + 2.5, 1.4, BASS, nr(akk[1]) if nr(akk[1]) < 48 else tief, k)
        if 8 <= i < 26:  # Bratschen tupfen sehr leise die Mitte
            for x, n in ((1, 2), (2, 3), (3, 2)):
                s.ton(a + x, 0.8, ZUPF, akk[n], k - 6)
    s.mischung = {KLAVIER: (0.0, 0.32, 3400), STREICHER: (-0.5, 0.45, 3800), FLAECHE: (-5.0, 0.4, 1800), BASS: (-2.5, 0.25, 2500), ZUPF: (-10.0, 0.5, 3500)}
    s.pegel = -22.5
    s.schweller([(0, 30), (4, 45), (8, 58), (12, 76), (17, 92), (20, 80), (24, 66), (27, 30), (28, 0)])
    s.ton(28 * 4, 6, KLAVIER, "d2", 32), s.ton(28 * 4 + 0.1, 6, KLAVIER, "a3", 30), s.ton(28 * 4 + 0.2, 6, KLAVIER, "f#4", 32)
    s.pedal.append(112)
    return s


def sandkorn():
    """Tag 2: im Dreiertakt, F-Dur, Harfe tupft wie einzelne Körner, Klavier antwortet."""
    s = Stueck(76, 2, 3)
    akk = [["f2", "c3", "a3", "e4"], ["d2", "a2", "f3", "c4"], ["hb1", "f2", "d3", "a3"], ["c2", "g2", "e3", "d4"],
           ["a2", "e3", "c4", "g4"], ["d2", "a2", "f3", "c4"], ["g2", "d3", "hb3", "f4"], ["c2", "g2", "f3", "hb3"]]
    muster = [(0, 0), (1, 1), (1.5, 2), (2, 3)]
    for i in range(48):
        s.begleitung(i, akk[i % 8], muster if i % 16 < 14 else [(0, 0), (1, 1), (2, 2)], 31)
    m1 = "c5:3 a4:2 c5:1 d5:3 -:3 g5:3 f5:2 d5:1 c5:3 -:3"
    m2 = "e5:2 f5:1 a5:3 f5:2 d5:1 e5:3 c5:3 a4:2 c5:1 hb4:3 g4:3"
    s.melodie(8, m1, 49)
    s.melodie(16, m2, 51)
    s.melodie(24, "a5:3 g5:2 f5:1 f5:3 e5:3 c5:3 d5:2 f5:1 g5:3 e5:3", 52)
    s.melodie(32, m1, 47)
    s.melodie(40, "a4:3 f4:3 d4:3 g4:3 -:3 c5:3 hb4:3 g4:3", 43)
    koerner = [(4, "a5"), (10, "e6"), (14, "c6"), (22, "g5"), (25, "a5"), (28, "d6"), (35, "g5"), (40, "c6"), (43, "a5"), (46, "g5")]
    for wdh in (0, 48, 96):
        for sch, n in koerner:
            if s.rng.random() < 0.8:
                s.ton(sch + wdh, 3, HARFE, n, 38)
    for i in range(16, 44):
        a = akk[i % 8]
        s.flaeche(i, 1, [nr(a[2]), nr(a[3])] + [nr(a[1]) + 12 if nr(a[1]) < 48 else nr(a[1])], staerke=38)
    s.schweller([(0, 0), (16, 12), (24, 60), (31, 72), (36, 45), (44, 5)])
    s.ton(48 * 3, 6, KLAVIER, "f2", 30), s.ton(48 * 3 + 0.12, 6, KLAVIER, "c4", 30), s.ton(48 * 3 + 0.24, 6, KLAVIER, "a4", 32)
    s.pedal.append(144)
    return s


def nacht():
    """Nacht: h-Moll, sehr langsam, tiefe Streicher, einzelne Töne mit langem Nachhall."""
    s = Stueck(48, 3)
    akk = [("h1 f#2", "h2 f#3 d4"), ("g1 d2", "h2 g3 d4"), ("d2 a2", "a2 f#3 d4"), ("a1 e2", "a2 e3 c#4"),
           ("h1 f#2", "h2 f#3 d4"), ("e2 h2", "h2 g3 e4"), ("g1 d2", "h2 d3 a3"), ("f#1 c#2", "c#3 f#3 h3")]
    for i in range(24):
        tief, hoch = akk[i % 8]
        s.pedal.append(4 * i)
        for k, n in enumerate(tief.split()):
            s.ton(4 * i + 0.08 * k, 4, KLAVIER, n, 30 - 2 * k)
        s.flaeche(i, 1, hoch.split(), staerke=40)
        s.flaeche(i, 1, hoch.split()[:2], FLAECHE, 34)
    s.melodie(4, "-:2 f#5:2 e5:4 -:2 d5:1 c#5:1 h4:4", 40)
    s.melodie(8, "d5:3 e5:1 f#5:4 -:1 a5:1 g5:1 f#5:1 e5:4", 43)
    s.melodie(12, "f#5:2 d5:2 e5:3 h4:1 d5:4 c#5:4", 42)
    s.melodie(16, "h5:4 -:2 a5:1 g5:1 f#5:4 e5:2 c#5:2", 43)
    s.melodie(20, "d5:4 h4:4 -:2 a4:2 f#4:4", 36)
    s.schweller([(0, 30), (4, 52), (10, 72), (13, 58), (17, 78), (21, 45), (24, 8)])
    for k, n in enumerate("h1 f#2 d3 f#3 h3".split()):
        s.ton(96 + 0.14 * k, 8, KLAVIER, n, 28)
    s.pedal.append(96)
    return s


def hochzeitsflug():
    """Hochzeitsflug: schneller Walzer, ein Takt = eine Sekunde, auf den 66-s-Film gelegt
    (Nest 0, Halm 13, Abheben 23, in der Luft 25, Sturz 38, am Boden 41, Flügel ab 46, Glas 54,5)."""
    s = Stueck(180, 4, 3)
    s.zeit = lambda schlag: np.asarray(schlag, float) / 3
    s.frei, s.pegel = 0.006, -21.0
    s.mischung = {KLAVIER: (-5, 0.30, 6000), GEIGEN: (0, 0.40, 7500), STREICHER: (-5, 0.45, 5000), ZUPF: (-5, 0.35, 6500), BASS: (-4, 0.25, 3500),
                  HORN: (-5, 0.50, 3500), FLOETE: (-7, 0.45, 8000), HARFE: (-8, 0.45, 8000), GLOCKEN: (-15, 0.5, 9000), PAUKE: (-4, 0.35, 3000),
                  BECKEN: (-9, 0.4, 11000)}

    #        Takt 0                         6 Ameisen am Nest                  13 den Halm hinauf, jede Stufe höher
    folge = ("G G G G Em Em C C D7 D7 G Em D7 " "Em Em F#m F#m G G A A Hm E7 E7 E7 "
             # 25 Flug, einen Ton höher                    38 Sturz    41 Boden, 46 Flügel ab
             "A A F#m F#m D D A E F#m C#m D D D7 " "G Em D7 G G Em C D7 " "G G Em Em C C Am D7 D7 "
             # 55 Glas
             "G G Em Em C D7 G C D7 G G").split()
    AKK = {"G": "g2 h3 d4 g4", "Em": "e2 h3 e4 g4", "C": "c3 c4 e4 g4", "D7": "d2 c4 d4 f#4", "F#m": "f#2 a3 c#4 f#4", "A": "a2 a3 c#4 e4", "Hm": "h2 h3 d4 f#4",
           "E7": "e2 g#3 d4 e4", "D": "d2 a3 d4 f#4", "E": "e2 g#3 h3 e4", "C#m": "c#3 g#3 c#4 e4", "Am": "a2 a3 c4 e4"}

    # Stärke je Abschnitt
    def kraft(t):
        return float(np.interp(t, [0, 2, 12, 13, 22, 25, 37, 40, 41, 45, 46, 53, 54.5, 55, 63], [66, 74, 80, 80, 94, 104, 102, 92, 78, 80, 84, 98, 92, 78, 84]))

    for t, name in enumerate(folge):
        tief, *hoch = AKK[name].split()
        k = kraft(t)
        voll, still = 25 <= t < 38, t in (41, 64, 65)
        if t == 65:
            continue
        s.ton(3 * t, 1.6, BASS, tief, k)
        if voll or 46 <= t < 54 or t < 25:
            s.ton(3 * t, 1.5, KLAVIER, nr(tief) - 12 if nr(tief) > 40 else tief, k - 14)
        if still:
            continue
        # Wiener Walzer: die Zwei kommt eine Spur zu früh
        for schlag, d in ((0.93, 0), (2.0, -7)):
            for n in hoch:
                s.ton(3 * t + schlag, 0.7, ZUPF, n, k - 8 + d)
                s.ton(3 * t + schlag, 0.6, KLAVIER, n, k - 26 + d)
        s.pedal.append(3 * t)

    def lied(takt, text, *stimmen):
        """stimmen = (Stimme, Oktaven, Unterschied in der Stärke)"""
        for st, okt, d in stimmen:
            x = 3 * takt
            for teil in text.split():
                n, l = teil.split(":")
                l = float(l)
                if n != "-":
                    betont = 6 if abs(x % 3) < 0.01 else 0
                    s.ton(x, l * (0.97 if l >= 1 else 0.85), st, nr(n) + 12 * okt, kraft(x / 3) + d + betont)
                x += l

    # Nest: Zupfen und Flöte, neugierig, vorwärts
    thema = "d5:2 h4:1 d5:2 g5:1 f#5:1 g5:1 e5:1 h4:3 c5:1 e5:1 g5:1 a5:2 g5:1 f#5:1 e5:1 d5:1 a5:3 h5:2 g5:1 "
    lied(0, "d4:1 g4:1 h4:1 d5:1 g5:1 h5:1", (HARFE, 0, 4))
    lied(2, thema + "e5:1 f#5:1 g5:1 a5:1.5 h5:0.5 c6:0.5 d6:0.5", (FLOETE, 0, 6), (ZUPF, 0, 4))
    lied(6, "c5:1 e5:1 g5:1 a5:2 g5:1 f#5:1 e5:1 d5:1 a5:3 h5:2 g5:1 e5:1 f#5:1 g5:1 a5:3", (GEIGEN, 0, 0))
    # Halm hinauf: dasselbe Motiv, jedes Mal eine Stufe höher
    for t, (a, b, c, d, e) in zip((13, 15, 17, 19), [x.split() for x in ("e5 f#5 g5 h5 g5", "f#5 g#5 a5 c#6 a5", "g5 a5 h5 d6 h5", "a5 h5 c#6 e6 c#6")]):
        lied(t, f"{a}:0.5 {b}:0.5 {c}:1 {d}:1 {e}:1 {c}:0.5 {b}:0.5 {c}:0.5 {b}:0.5", (GEIGEN, 0, 0), (FLOETE, 0, -4))
    lied(21, "h5:1 c#6:1 d6:1 e5:0.5 g#5:0.5 h5:0.5 d6:0.5 h5:0.5 g#5:0.5 e5:0.5 g#5:0.5 h5:0.5 d6:0.5 e6:0.5 d6:0.5 "
             "e5:0.5 f#5:0.5 g#5:0.5 h5:0.5 d6:0.5 g#6:0.5", (GEIGEN, 0, 2), (FLOETE, 0, 0))
    # Flug: weit und hell, Geigen in Oktaven, Hörner darunter
    flug = ("a6:2 e6:1 c#6:2 e6:1 f#6:2 c#6:1 a5:1 c#6:1 f#6:1 a6:2 f#6:1 d6:1 e6:1 f#6:1 e6:2 c#6:1 h5:3 "
            "a5:1 c#6:1 f#6:1 g#6:2 e6:1 f#6:1 g6:1 a6:1 h6:2 a6:1 f#6:0.5 e6:0.5 d6:0.5 c6:0.5 a5:0.5 f#5:0.5")
    lied(25, flug, (GEIGEN, 0, 2), (GEIGEN, -1, -4), (FLOETE, 0, -4))
    lied(25, "a3:3 c#4:3 f#4:3 c#4:3 d4:3 f#4:2 a4:1 e4:3 g#4:3 f#4:3 e4:3 d4:3 f#4:3 c4:3", (HORN, 0, -4))
    lied(25, "e4:3 e4:3 a4:3 a4:3 a4:3 d4:3 c#4:3 h3:3 c#4:3 g#4:3 a4:3 a4:3 a4:3", (HORN, 0, -8))
    # Sturz: Läufe abwärts, dann der Boden
    lied(38, "g6:0.5 f#6:0.5 e6:0.5 d6:0.5 h5:0.5 g5:0.5 g6:0.5 e6:0.5 d6:0.5 h5:0.5 g5:0.5 e5:0.5 d6:0.5 c6:0.5 a5:0.5 f#5:0.5 d5:0.5 c5:0.5",
         (GEIGEN, 0, 0), (FLOETE, 0, -4))
    lied(41, "h4:1", (GEIGEN, 0, 6), (GEIGEN, -1, 2))
    # Am Boden: nur Zupfen und Flöte, wie Tasten mit den Fühlern
    lied(42, "-:1 d5:1 g5:1 h4:1 e5:1 g5:1 c5:1 e5:1 c6:1 a5:1 f#5:1 d5:1", (FLOETE, 0, 2), (ZUPF, 0, 6))
    # Flügel ab, das Thema kommt voll zurück
    lied(46, "d5:2 h4:1 d5:2 g5:1 f#5:1 g5:1 e5:1 h4:3 c5:1 e5:1 g5:1 a5:2 g5:1 c6:1 h5:1 a5:1 f#5:1 a5:1 c6:1 d6:3", (GEIGEN, 0, 2), (GEIGEN, 1, -10), (FLOETE, 1, -8))
    lied(46, "g3:3 h3:3 h3:3 g3:3 c4:3 e4:3 e4:3 d4:3 c4:3", (HORN, 0, -6))
    # Glas: das Thema noch einmal wie eine Spieluhr, heller Schluss
    lied(55, "d5:2 h4:1 d5:2 g5:1 f#5:1 g5:1 e5:1 h4:3 c5:1 e5:1 g5:1 f#5:1 a5:1 d6:1 h5:2 g5:1 e5:1 g5:1 c6:1 a5:1 h5:1 f#5:1 g5:4",
         (GLOCKEN, 1, 0), (HARFE, 0, 2), (GEIGEN, 0, -10))
    for k, n in enumerate("g2 d3 h3 d4 g4 h4 d5 g5".split()):
        s.ton(64 * 3 + 0.12 * k, 5, HARFE, n, 60)
    s.pedal.append(64 * 3)

    # Harfe rauscht in den Flug und ins Glas hinein
    for t, l, a in ((24, 3, "e4 g#4 h4 d5"), (54.5, 1.5, "d4 f#4 a4 c5")):
        toene = [nr(n) + 12 * o for o in range(2) for n in a.split()] + [nr(a.split()[0]) + 24]
        for k, n in enumerate(toene):
            s.ton(3 * t + l * k / len(toene), 2, HARFE, n, 62 + 3 * k)
    # liegende Streicher
    for a, b in ((6, 13), (13, 41), (46, 64)):
        for t in range(a, b):
            for n in AKK[folge[t]].split()[1:]:
                s.ton(3 * t, 2.95, STREICHER, n, 58)
    # Pauke: Wirbel vor dem Abheben, dann die schweren Takte
    for a, b, n in ((21.0, 23.0, "h2"), (23.0, 25.0, "e2"), (40.0, 41.0, "d2"), (53.0, 54.5, "d2")):
        x = 3 * a
        while x < 3 * b - 0.05:
            s.ton(x, 0.3, PAUKE, n, 28 + 62 * (x / 3 - a) / (b - a) * (0.6 if a == 21.0 else 1))
            x += 0.25
    for t, n in ((25, "a2"), (27, "f#2"), (29, "d2"), (31, "a2"), (33, "f#2"), (35, "d2"), (36, "d2"), (38, "g2"), (41, "g2"), (46, "g2"), (50, "c3"), (64, "g2")):
        s.ton(3 * t, 2, PAUKE, n, 100 if t in (25, 41) else 78 if t < 60 else 55)
    for t, v in ((25, 104), (33, 80), (41, 92), (46, 70)):
        s.ton(3 * t, 9, BECKEN, 59, v)
    s.laut = [(3 * t, w) for t, w in ((0, 70), (6, 84), (13, 88), (22, 106), (25, 118), (37, 116), (40, 108), (41, 94), (46, 98), (53, 114), (55, 88), (63, 88), (66, 0))]
    s.ende = 66 * 3
    return s


def winter():
    """Winterruhe: a-Moll/C-Dur, sehr sparsam, hohe Harfe wie Eis, lange Pausen."""
    s = Stueck(50, 5)
    akk = ["a2 e3 c4", "f2 c3 a3", "c3 g3 e4", "g2 d3 h3", "a2 e3 h3", "f2 c3 g3", "d2 a2 f3", "e2 h2 a3"]
    for i in range(20):
        t = akk[i % 8].split()
        s.pedal.append(4 * i)
        s.ton(4 * i, 4, KLAVIER, t[0], 30)
        s.ton(4 * i + 1, 3, KLAVIER, t[1], 26)
        s.ton(4 * i + 2, 2, KLAVIER, t[2], 27)
        if 2 <= i < 19:
            s.flaeche(i, 1, [nr(t[1]), nr(t[2]), nr(t[2]) + 12 if i % 4 == 2 else nr(t[1]) + 12], staerke=36)
    s.melodie(4, "e5:4 -:2 h4:2 c5:4 -:4", 40)
    s.melodie(8, "-:1 e5:1 a5:2 g5:4 e5:3 d5:1 h4:4", 42)
    s.melodie(12, "c5:4 -:2 d5:2 a4:4 -:4", 39)
    s.melodie(16, "e5:3 c5:1 a4:4 -:4", 35)
    for sch, n in [(6, "e6"), (15, "h5"), (30, "c6"), (31, "e6"), (46, "g5"), (54, "a5"), (62, "e6"), (71, "c6"), (74, "h5")]:
        s.ton(sch, 4, HARFE, n, 30)
    s.schweller([(0, 0), (2, 20), (7, 50), (11, 62), (15, 40), (19, 5)])
    for k, n in enumerate("a2 e3 c4 e4".split()):
        s.ton(80 + 0.15 * k, 8, KLAVIER, n, 26)
    s.pedal.append(80)
    return s


STUECKE = {"M_Erde": erde, "M_Sandkorn": sandkorn, "M_Nacht": nacht, "M_Hochzeitsflug": hochzeitsflug, "M_Winter": winter}


# ------------------------------------------------------------------------------------------------ Klang

def filt(x, art, f, ordnung=1):
    return sosfilt(butter(ordnung, f, art, fs=SR, output="sos"), x, axis=0)


def hall(x, sekunden, seed=5):
    """Weicher, dunkler Saal: Höhen verklingen schneller."""
    rng = np.random.default_rng(seed)
    n = int(SR * sekunden * 1.3)
    t = np.arange(n) / SR
    ir = np.zeros((n, 2))
    grenzen = [120, 350, 900, 2200, 5000, 9000]
    for lo, hi, mal in zip(grenzen[:-1], grenzen[1:], [1.0, 1.0, 0.85, 0.6, 0.35]):
        r = sosfiltfilt(butter(2, [lo, hi], "band", fs=SR, output="sos"), rng.normal(0, 1, (n, 2)), axis=0)
        r /= np.sqrt(np.mean(r ** 2))
        ir += r * np.exp(-6.9 * t / (sekunden * mal))[:, None] * mal
    ir *= np.clip((t - 0.018) / 0.03, 0, 1)[:, None]
    ir /= np.sqrt(np.sum(ir ** 2, 0))
    m = len(x) + n
    return np.fft.irfft(np.fft.rfft(x, m, axis=0) * np.fft.rfft(ir, m, axis=0), m, axis=0)


def rendern(stueck, bank):
    """Jede Stimme einzeln rechnen, dann mischen."""
    spuren = {}
    with tempfile.TemporaryDirectory() as tmp:
        for st in stueck.mischung:
            mid, wav = os.path.join(tmp, "a.mid"), os.path.join(tmp, "a.wav")
            if not stueck.midi(st, mid):
                continue
            subprocess.run(["fluidsynth", "-ni", "-q", "-R", "0", "-C", "0", "-g", "0.8", "-r", str(SR), "-O", "float", "-T", "wav", "-F", wav, bank, mid],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            spuren[st] = sf.read(wav, always_2d=True)[0]
    n = max(len(x) for x in spuren.values())
    ref = None
    out = np.zeros((n + int(SR * 4.2), 2))
    for st, x in spuren.items():
        db, nass, hoehen = stueck.mischung[st]
        x = np.pad(x, ((0, n - len(x)), (0, 0)))
        x = filt(filt(x, "low", hoehen), "high", 45, 2)
        # auf gleiche Lautheit bringen, dann nach MISCHUNG
        laut = np.sqrt(np.mean(x[np.abs(x).max(1) > 1e-4] ** 2))
        if st == KLAVIER:
            ref = laut
        x *= 10 ** (db / 20) * (ref or laut) / laut
        h = hall(x, 3.2)
        out[:n] += x * (1 - 0.4 * nass)
        m = min(len(out), len(h))
        out[:m] += nass * h[:m]
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    bank = sys.argv[1]
    ziel = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else ZIEL)
    os.makedirs(ziel, exist_ok=True)
    for name in sys.argv[3:] or STUECKE:
        stueck = STUECKE[name]()
        x = rendern(stueck, bank)
        if name == "M_Hochzeitsflug":
            x = x[: int(SR * 71)]
        laut = np.where(np.abs(x).max(1) > 10 ** (-70 / 20) * np.abs(x).max())[0][-1]
        x = x[: min(len(x), laut + SR // 2)]
        n = SR * 2
        x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n))[:, None]
        x *= 10 ** (stueck.pegel / 20) / np.sqrt(np.mean(x ** 2))  # ruhige Stücke gleich laut, der Film etwas lauter
        spitze = np.abs(x).max()
        if spitze > 0.9:
            x *= 0.9 / spitze
        pfad = os.path.join(ziel, name + ".ogg")
        with sf.SoundFile(pfad, "w", SR, 2, format="OGG", subtype="VORBIS", compression_level=0.4) as f:
            for i in range(0, len(x), 4096):
                f.write(x[i:i + 4096])
        print("%-18s %5.1f s  %5.0f kB  Spitze %.2f" % (name, len(x) / SR, os.path.getsize(pfad) / 1024, np.abs(x).max()), flush=True)


if __name__ == "__main__":
    main()
