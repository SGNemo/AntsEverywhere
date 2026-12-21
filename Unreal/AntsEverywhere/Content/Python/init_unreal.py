# -*- coding: utf-8 -*-
"""
Läuft automatisch, wenn Unreal dieses Projekt öffnet (Unreal führt init_unreal.py aus Content/Python aus).
- Fehlt die Szene oder ist ae_aufbau.VERSION neuer als beim letzten Aufbau: Materialien + Szene aufbauen.
- Immer: Menü "AntsEverywhere" in der Menüleiste (Szene neu aufbauen, Claude-Verbindung einrichten).
"""
import os
import traceback

import unreal

import ae_aufbau


def is_game():
    """True im Spielstart ohne Editor (-game, gepackte .exe): dann kein Aufbau, kein Menü, keine Dialoge."""
    try:
        if not unreal.SystemLibrary.is_editor():
            return True
    except Exception:  # noqa: BLE001
        pass
    try:
        args = unreal.SystemLibrary.get_command_line().lower().split()
    except Exception:  # noqa: BLE001
        return False
    return "-game" in args or "-server" in args


def dialog(title, text):
    """Meldung im Editor; ohne Editor (oder falls nicht verfügbar) nur ins Log."""
    unreal.log("[AntsEverywhere] " + title + ": " + text.replace("\n", " "))
    if is_game():
        return
    try:
        unreal.EditorDialog.show_message(title, text, unreal.AppMsgType.OK)
    except Exception:  # noqa: BLE001
        pass


_job = None
_job_handle = None
_wait = 0


def _fail():
    msg = traceback.format_exc()
    unreal.log_error("[AntsEverywhere] Aufbau fehlgeschlagen:\n" + msg)
    dialog(
        "AntsEverywhere",
        "Beim Aufbau ist etwas schiefgegangen.\n\nBitte unten 'Output Log' öffnen, "
        "nach Zeilen mit [AntsEverywhere] suchen und einen Screenshot an Claude schicken.\n\n" + msg[-900:])


def _job_tick(_dt):
    """Führt den Aufbau Schritt für Schritt aus, zwischen den Schritten laufen normale Editor-Frames."""
    global _wait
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


def run_build():
    global _job, _job_handle, _wait
    if _job is not None:
        unreal.log_warning("[AntsEverywhere] Aufbau läuft schon")
        return
    try:
        _job = ae_aufbau.build()
    except Exception:  # noqa: BLE001
        _fail()
        return
    _wait = 0
    _job_handle = unreal.register_slate_post_tick_callback(_job_tick)


def console(cmd):
    try:
        unreal.SystemLibrary.execute_console_command(None, cmd)
    except Exception as e:  # noqa: BLE001
        unreal.log_warning("[AntsEverywhere] Befehl '%s': %s" % (cmd, e))


def mcp_setup():
    """Startet den Unreal-MCP-Server (falls aus) und schreibt .mcp.json für Claude Code in den Projektordner."""
    console("ModelContextProtocol.StartServer")
    console("ModelContextProtocol.GenerateClientConfig ClaudeCode")
    path = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), ".mcp.json")
    ok = os.path.isfile(path)
    dialog(
        "AntsEverywhere: Claude-Verbindung",
        ("Fertig. Die Datei .mcp.json liegt im Projektordner:\n" + path +
         "\n\nClaude kann den Editor jetzt über http://127.0.0.1:8000/mcp steuern, solange Unreal offen ist.")
        if ok else
        ("Die Datei .mcp.json wurde nicht gefunden.\n\nBitte prüfen: Edit > Plugins > 'Unreal MCP' und 'All Toolsets' "
         "angehakt? Danach Unreal neu starten und diesen Menüpunkt noch einmal wählen."))


def slow_camera():
    """Das Terrarium ist nur ~30 cm groß: Editor-Kamera langsam, Nahgrenze 2 mm."""
    console("r.SetNearClipPlane 0.2")
    try:
        st = unreal.get_default_object(unreal.LevelEditorViewportSettings)
    except Exception:  # noqa: BLE001
        return
    for prop, val in (("camera_speed", 1), ("camera_speed_scalar", 0.1), ("mouse_scroll_camera_speed", 1)):
        try:
            st.set_editor_property(prop, val)
        except Exception as e:  # noqa: BLE001
            unreal.log_warning("[AntsEverywhere] Kameratempo %s: %s" % (prop, e))


def _entry(sub, section, name, label, tip, command):
    e = unreal.ToolMenuEntry(name=name, type=unreal.MultiBlockType.MENU_ENTRY)
    e.set_label(label)
    e.set_tool_tip(tip)
    e.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, "", command)
    sub.add_menu_entry(section, e)


def _add_menu():
    menus = unreal.ToolMenus.get()
    main = menus.find_menu("LevelEditor.MainMenu")
    if main is None:
        return
    sub = main.add_sub_menu("AntsEverywhere", "AntsEverywhere", "AntsEverywhere", "AntsEverywhere")
    _entry(sub, "Szene", "AE_Neu", "Szene neu aufbauen",
           "Materialien, Texturen und die Terrarium-Szene neu anlegen",
           "import importlib, ae_aufbau, init_unreal; importlib.reload(ae_aufbau); init_unreal.run_build()")
    _entry(sub, "Claude", "AE_MCP", "Claude-Verbindung einrichten (MCP)",
           "Startet den Unreal-MCP-Server und schreibt .mcp.json, damit Claude den Editor steuern kann",
           "import init_unreal; init_unreal.mcp_setup()")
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
    slow_camera()
    try:
        _add_menu()
    except Exception:  # noqa: BLE001
        unreal.log_warning("[AntsEverywhere] Menü nicht angelegt:\n" + traceback.format_exc())
    if ae_aufbau.built_version() < ae_aufbau.VERSION or not unreal.EditorAssetLibrary.does_asset_exist(ae_aufbau.LEVEL):
        unreal.log("[AntsEverywhere] Szene fehlt oder ist veraltet: wird jetzt aufgebaut …")
        run_build()


if is_game():
    unreal.log("[AntsEverywhere] Spielstart ohne Editor: kein Szenen-Aufbau")
    _handle = None
else:
    _handle = unreal.register_slate_post_tick_callback(_on_tick)
