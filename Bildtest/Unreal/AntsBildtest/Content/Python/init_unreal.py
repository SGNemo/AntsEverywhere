# -*- coding: utf-8 -*-
"""
Läuft automatisch, wenn Unreal dieses Projekt öffnet (Unreal führt init_unreal.py aus Content/Python aus).
- Solange kein vollständiger Aufbau gelungen ist (Datei Saved/Bildtest_fertig.txt fehlt): baut die Bildtest-Szene aus dem Ordner "Daten" auf (bildtest_aufbau.build).
- Immer: Menü "AntsEverywhere" in der Menüleiste mit "Bildtest neu aufbauen".
"""
import traceback

import unreal

import bildtest_aufbau


_job = None
_job_handle = None
_wait = 0


def _fail():
    msg = traceback.format_exc()
    unreal.log_error("[Bildtest] Aufbau fehlgeschlagen:\n" + msg)
    unreal.EditorDialog.show_message(
        "AntsEverywhere Bildtest",
        "Beim Aufbau ist etwas schiefgegangen.\n\nBitte unten 'Output Log' öffnen, "
        "nach Zeilen mit [Bildtest] suchen und einen Screenshot an Claude schicken.\n\n" + msg[-900:],
        unreal.AppMsgType.OK)


def _job_tick(_dt):
    """Führt den Aufbau Schritt für Schritt aus, zwischen den Schritten laufen normale Editor-Frames."""
    global _job, _job_handle, _wait
    if _wait > 0:
        _wait -= 1
        return
    try:
        _wait = int(next(_job) or 0)
    except StopIteration:
        _stop_job()
    except Exception:  # noqa: BLE001
        _stop_job()
        _fail()


def _stop_job():
    global _job, _job_handle
    if _job_handle is not None:
        unreal.unregister_slate_post_tick_callback(_job_handle)
    _job = None
    _job_handle = None


def _run_build():
    global _job, _job_handle, _wait
    if _job is not None:
        unreal.log_warning("[Bildtest] Aufbau läuft schon")
        return
    try:
        _job = bildtest_aufbau.build()
    except Exception:  # noqa: BLE001
        _fail()
        return
    _wait = 0
    _job_handle = unreal.register_slate_post_tick_callback(_job_tick)


def _add_menu():
    menus = unreal.ToolMenus.get()
    main = menus.find_menu("LevelEditor.MainMenu")
    if main is None:
        return
    sub = main.add_sub_menu("AntsEverywhere", "Bildtest", "AntsEverywhere", "AntsEverywhere")
    entry = unreal.ToolMenuEntry(name="BildtestNeu", type=unreal.MultiBlockType.MENU_ENTRY)
    entry.set_label("Bildtest neu aufbauen")
    entry.set_tool_tip("Importiert Sand, Ameisen und Texturen aus dem Ordner 'Daten' neu und baut die Szene auf")
    entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, "",
                             "import importlib, bildtest_aufbau, init_unreal; importlib.reload(bildtest_aufbau); init_unreal._run_build()")
    sub.add_menu_entry("Bildtest", entry)
    menus.refresh_all_widgets()


_handle = None
_ticks = 0


def _on_tick(_dt):
    # ein paar Frames warten, bis der Editor ganz geladen ist
    global _handle, _ticks
    _ticks += 1
    if _ticks < 30:
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    try:
        _add_menu()
    except Exception:  # noqa: BLE001
        unreal.log_warning("[Bildtest] Menü nicht angelegt:\n" + traceback.format_exc())
    import os
    if not os.path.exists(bildtest_aufbau.done_marker()):
        unreal.log("[Bildtest] Szene noch nicht (vollständig) aufgebaut: wird jetzt aufgebaut …")
        _run_build()


_handle = unreal.register_slate_post_tick_callback(_on_tick)
