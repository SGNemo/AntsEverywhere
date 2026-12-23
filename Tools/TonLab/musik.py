#!/usr/bin/env python3
"""Die Musik des Spiels: fünf ruhige Stücke, eigens für das Spiel geschrieben (Noten stehen unten in dieser Datei).

    python3 Tools/TonLab/musik.py KLANGBANK.sf2 [ZIEL] [stück ...]

KLANGBANK: MuseScore_General_Full.sf2 (MIT-Lizenz, siehe Rohdaten/Ton/LIZENZEN.md), aus dem Ubuntu/Debian-Paket
    apt-get download musescore-general-soundfont-lossless && dpkg -x musescore-general-*.deb bank
Braucht fluidsynth sowie numpy, scipy, soundfile, mido aus pip.

Klang: weiches Klavier (oben abgedämpft wie mit Filz), leise Streicher, wenig Harfe, viel Raum. Kein Schlagzeug, keine Loops:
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
KLAVIER, STREICHER, HARFE, FLAECHE = 0, 1, 2, 3
PROGRAMM = {KLAVIER: (8, 0), STREICHER: (0, 49), HARFE: (0, 46), FLAECHE: (0, 89)}  # Bank, Programm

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
        v = self.zeit
        for schlag, l, st, n, vel in self.noten:
            if st != stimme:
                continue
            frei = self.rng.normal(0, 0.010) if stimme in (KLAVIER, HARFE) else self.rng.uniform(0, 0.03)
            a = max(0, v(schlag) + 0.05 + frei)
            b = max(a + 0.1, v(schlag + l * 0.98) + 0.05)
            ev.append((a, 2, mido.Message("note_on", note=n, velocity=int(np.clip(vel + self.rng.normal(0, 2.2), 12, 95)), channel=0)))
            ev.append((b, 0, mido.Message("note_off", note=n, channel=0)))
        if not ev:
            return False
        if stimme in (KLAVIER, HARFE):
            for p in sorted(set(self.pedal)):
                t = v(p) + 0.05
                ev.append((max(0, t - 0.02), 1, mido.Message("control_change", control=64, value=0, channel=0)))
                ev.append((t + 0.07, 1, mido.Message("control_change", control=64, value=110, channel=0)))
        elif self.laut:
            pk = sorted(self.laut)
            for s in np.arange(0, self.ende, 0.25):
                w = np.interp(s, [p[0] for p in pk], [p[1] for p in pk])
                ev.append((v(s), 1, mido.Message("control_change", control=11, value=int(np.clip(w, 1, 127)), channel=0)))
        ev.sort(key=lambda e: (e[0], e[1]))
        mid = mido.MidiFile(ticks_per_beat=TPB)
        tr = mido.MidiTrack()
        mid.tracks.append(tr)
        bank, prog = PROGRAMM[stimme]
        tr.append(mido.Message("control_change", control=0, value=bank, channel=0))
        tr.append(mido.Message("program_change", program=prog, channel=0))
        je = TPB / 0.5  # 120 Schläge/min im MIDI: die Zeiten sind schon ausgerechnet
        jetzt = 0
        for a, _, m in ev:
            k = int(round(a * je))
            tr.append(m.copy(time=max(0, k - jetzt)))
            jetzt = max(jetzt, k)
        mid.save(pfad)
        return True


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
    s.schweller([(0, 0), (8, 25), (12, 62), (17, 84), (20, 66), (24, 48), (26, 10)])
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
    """Startmenü und Hochzeitsflug: 66 s wie der Film (Nest 0, Halm 13, Abflug 25, Landung 38, Glas 54,5)."""
    s = Stueck(60, 4)  # ein Schlag = eine Sekunde
    s.zeit = lambda schlag: np.asarray(schlag, float)
    # (Beginn, Länge, Bass+Akkord, Streicher)
    teile = [(0, 4, "g2 d3 h3 d4", ""), (4, 4, "e2 h2 g3 d4", ""), (8, 5, "c2 g2 e3 h3", "e3 h3 g4"),
             (13, 4, "g2 d3 a3 h3", "d3 h3 g4"), (17, 4, "d2 a2 f#3 e4", "d3 a3 f#4"), (21, 4, "c2 g2 e3 d4", "e3 g3 d4"),
             (25, 3, "g2 d3 h3 g4", "g3 d4 h4"), (28, 3, "d2 a2 f#3 d4", "f#3 d4 a4"), (31, 3.5, "e2 h2 g3 e4", "g3 e4 h4"), (34.5, 3.5, "c2 g2 e3 c4", "g3 e4 c5"),
             (38, 4, "a2 e3 c4 g4", "e3 c4 g4"), (42, 4, "h1 f#2 d3 a3", "d3 a3 f#4"), (46, 4, "c2 g2 e3 h3", "e3 h3 g4"), (50, 4.5, "d2 a2 g3 a3", "d3 a3 g4"),
             (54.5, 5, "g2 d3 h3 d4", "d3 h3"), (59.5, 6.5, "g1 d2 a3 h3", "d3 g3")]
    for a, l, klang, st in teile:
        t = klang.split()
        s.pedal.append(a)
        schnell = 25 <= a < 38
        folge = [0, 1, 2, 3, 2, 1] if schnell else [0, 1, 2, 3]
        schritt = 0.5 if schnell else 1.0
        x, k = 0.0, 0
        while x < l - 0.25 and (schnell or k < 4):
            s.ton(a + x, l - x, KLAVIER, t[folge[k % len(folge)]], (40 if schnell else 33) - (4 if k % len(folge) else 0))
            x += schritt
            k += 1
        for n in st.split():
            s.ton(a, l, STREICHER, n, 48)
    s.melodie(1, "-:3 h4:1 d5:2 e5:2 d5:4", 42)
    s.melodie(3.25, "h4:2 d5:2 a5:3 g5:1 e5:2 f#5:2", 48)
    s.melodie(6.25, "h5:2 g5:1 a5:3 h5:2 d6:1.5 c6:1 h5:1.5 g5:1", 60)
    s.melodie(9.5, "g5:3 e5:1 f#5:3 d5:1 e5:2 g5:2 a5:2 g5:2.5", 49)
    s.melodie(13.75, "d5:3 h4:4 g4:4", 38)
    s.laut = [(0, 0), (8, 20), (13, 45), (21, 62), (25, 92), (31, 104), (37.5, 88), (42, 58), (50, 60), (54.5, 40), (62, 22), (66, 0)]
    s.ende = 66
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
    MISCHUNG = {KLAVIER: (0.0, 0.30, 3200), STREICHER: (-3.0, 0.45, 3800), HARFE: (-3.0, 0.55, 5000), FLAECHE: (-13.0, 0.4, 1800)}  # dB, Hall, Höhen bis
    spuren = {}
    with tempfile.TemporaryDirectory() as tmp:
        for st in MISCHUNG:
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
        db, nass, hoehen = MISCHUNG[st]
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
        x = rendern(STUECKE[name](), bank)
        if name == "M_Hochzeitsflug":
            x = x[: int(SR * 71)]
        laut = np.where(np.abs(x).max(1) > 10 ** (-70 / 20) * np.abs(x).max())[0][-1]
        x = x[: min(len(x), laut + SR // 2)]
        n = SR * 2
        x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n))[:, None]
        x *= 10 ** (-24 / 20) / np.sqrt(np.mean(x ** 2))  # alle Stücke gleich laut, mit viel Luft nach oben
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
