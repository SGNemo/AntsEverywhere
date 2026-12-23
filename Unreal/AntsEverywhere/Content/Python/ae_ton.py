# -*- coding: utf-8 -*-
"""
Geräusche und Musik: importiert Rohdaten/Ton (erzeugt von Tools/TonLab, Herkunft in Rohdaten/Ton/LIZENZEN.md) nach
/Game/AntsEverywhere/Ton. Dateiname = Name im Spiel (Private/Ton/Core/TonRegie.cpp). S_Schleife_* laufen endlos.
Wird von ae_aufbau.py aufgerufen; build(h) ist ein Generator wie dort und benutzt dessen Helfer.
"""
import os

import unreal

EAL = unreal.EditorAssetLibrary
TON = "/Game/AntsEverywhere/Ton"


def build(h):
    ordner = os.path.join(os.path.dirname(h["raw_dir"]), "Ton")
    if not EAL.does_directory_exist(TON):
        EAL.make_directory(TON)
    dateien = sorted(f for f in os.listdir(ordner) if f.lower().endswith((".wav", ".ogg")))
    fehlt = []
    for k, datei in enumerate(dateien):
        name = os.path.splitext(datei)[0]
        pfad = TON + "/" + name
        if EAL.does_asset_exist(pfad):
            EAL.delete_asset(pfad)
        objs = h["import_file"](os.path.join(ordner, datei), TON, name)
        welle = next((o for o in objs if isinstance(o, unreal.SoundWave)), None) or unreal.load_asset(pfad)
        if not isinstance(welle, unreal.SoundWave):
            fehlt.append(datei)
            continue
        h["setp"](welle, "looping", name.startswith("S_Schleife_"))
        if k % 8 == 7:
            yield 2
    if fehlt:
        h["warn"]("Töne nicht importiert: " + ", ".join(fehlt))
    h["log"]("Ton: %d von %d Klängen importiert" % (len(dateien) - len(fehlt), len(dateien)))
    yield 5
