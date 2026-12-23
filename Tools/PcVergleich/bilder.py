# -*- coding: utf-8 -*-
"""Macht im laufenden Spiel immer dieselben Bilder (gleiches Nest, gleiche Kamera) und beendet das Spiel.
Wird von vergleich.py gestartet:  -ExecCmds="py <diese Datei>", Zielordner in der Umgebungsvariablen AE_BILDER.
Läuft in jedem Stand, der ant.restart, ant.speed, ant.pause und ant.xray kennt (braucht keinen neuen C++-Code)."""
import os
import traceback

import unreal

ZIEL = os.environ.get("AE_BILDER", "").replace("\\", "/")
NEST = 4242
# Name, Kamera und Blickpunkt in cm. Unreal: -X ist vorne, Y rechts, Z oben; Block 12 tief, 20 breit, 18 hoch,
# Mitte der Grundfläche am Ursprung des Terrariums.
BILDER = [
    ("1_vorne", (-44.0, 0.0, 15.0), (0.0, 0.0, 7.0), 40.0, False),
    ("2_schraeg", (-30.0, -28.0, 26.0), (0.0, 0.0, 7.0), 40.0, False),
    ("3_oben", (-16.0, 0.0, 40.0), (0.0, 0.0, 10.0), 40.0, False),
    ("4_oberflaeche_nah", (-13.0, -6.0, 19.0), (0.0, 0.0, 12.0), 40.0, False),
    ("5_scheibe_nah", (-13.0, 0.0, 9.0), (-6.0, 0.0, 9.0), 40.0, False),
    ("6_roentgen", (-44.0, 0.0, 15.0), (0.0, 0.0, 7.0), 40.0, True),
]


def welt():
    for w in unreal.ObjectIterator(unreal.World):
        try:
            if unreal.GameplayStatics.get_player_controller(w, 0):
                return w
        except Exception:  # noqa: BLE001  (Vorschau-Welten)
            continue
    return None


def ablauf():
    """Generator: jedes yield wartet so viele Sekunden."""
    w = None
    for _ in range(240):
        w = welt()
        if w:
            break
        yield 0.5
    if not w:
        raise RuntimeError("keine Spielwelt gefunden")
    pc = unreal.GameplayStatics.get_player_controller(w, 0)

    def konsole(c):
        unreal.SystemLibrary.execute_console_command(w, c, pc)

    yield 5.0
    konsole("ant.restart %d" % NEST)
    konsole("ant.speed 10")
    yield 30.0
    konsole("ant.pause")
    terr = None
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.AntTerrarium):
        terr = a
    if not terr:
        raise RuntimeError("kein Terrarium gefunden")
    spieler = pc.get_controlled_pawn()
    kam = spieler.get_component_by_class(unreal.CameraComponent)
    try:
        spieler.set_editor_property("depth_of_field", False)  # sonst bliebe die Schärfe an der alten Stelle
    except Exception:  # noqa: BLE001
        unreal.log_warning("[AE-Bilder] Tiefenschärfe nicht abschaltbar")
    yield 1.0
    spieler.set_actor_tick_enabled(False)  # ab hier stellt dieses Skript die Kamera
    m = terr.get_actor_location()
    roentgen = False
    for name, ort, ziel, winkel, x in BILDER:
        if x != roentgen:
            konsole("ant.xray")
            roentgen = x
        o = unreal.Vector(m.x + ort[0], m.y + ort[1], m.z + ort[2])
        z = unreal.Vector(m.x + ziel[0], m.y + ziel[1], m.z + ziel[2])
        kam.set_world_location_and_rotation(o, unreal.MathLibrary.find_look_at_rotation(o, z), False, False)
        kam.set_field_of_view(winkel)
        yield 4.0  # Licht und Kantenglättung einschwingen lassen
        konsole('Shot filename="%s/%s.png" -nosuffix' % (ZIEL, name))
        yield 1.5
    unreal.log("[AE-Bilder] fertig")
    konsole("quit")


_lauf, _warten, _griff = ablauf(), 0.0, None


def _tick(dt):
    global _warten
    _warten -= dt
    if _warten > 0:
        return
    try:
        _warten = next(_lauf)
    except StopIteration:
        unreal.unregister_slate_post_tick_callback(_griff)
    except Exception:  # noqa: BLE001
        unreal.log_error("[AE-Bilder] " + traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(_griff)
        w = welt()
        if w:
            unreal.SystemLibrary.execute_console_command(w, "quit")  # sonst beendet vergleich.py den Lauf nach Zeit


if ZIEL:
    _griff = unreal.register_slate_post_tick_callback(_tick)
else:
    unreal.log_error("[AE-Bilder] Umgebungsvariable AE_BILDER fehlt")
