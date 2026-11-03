# -*- coding: utf-8 -*-
"""Fenster- und Tuerplaetze nach innen holen (Spieltest-Befund S4-3, 2026-11-03).

Der Benutzer: "Die Soldaten gehen durch Waende und gehen dann auf ihre Position, aber ausserhalb der Waende."
Gemessen lagen 42 von 58 Plaetzen eines Hauses bis zu 0,60 m **vor** der Aussenwand.

Dieses Skript aendert nur, was falsch ist: Jeder Fenster- und Tuerplatz ausserhalb des Grundrisses wird an
dieselbe Stelle der Wand, aber nach innen versetzt, und seine Blickrichtung auf die Wandnormale gesetzt
(sie bestimmt auch den Schusssektor, S-M2). Die Verteilung der Plaetze entlang der Wand bleibt, wie sie ist -
die zehn Gebaeude aus `create_structures_content.py` haben ihre Plaetze von Hand und nicht aus dem Generator.

Aufruf (Editor geschlossen):
  "D:\\UE_5.7\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "D:\\MilSimClaude\\MilSim.uproject" ^
      -run=pythonscript -script="D:\\MilSimClaude\\Scripts\\Python\\fix_structure_slots.py" -unattended -nopause

Ausgabe steht in Saved/Logs/MilSim.log unter "[Plaetze]".
"""
import math

import unreal

WINDOW_INSET = 40.0     # wie MilSim::Building::WindowInset
DOOR_INSET = 60.0       # wie MilSim::Building::DoorInset


def log(text):
    unreal.log("[Plaetze] {}".format(text))


def wall_normal(x, y, half_x, half_y):
    """Nach aussen zeigende Normale der Wand, auf der der Platz liegt."""
    if half_x - abs(x) <= half_y - abs(y):
        return (1.0 if x >= 0.0 else -1.0, 0.0)
    return (0.0, 1.0 if y >= 0.0 else -1.0)


def main():
    paths = unreal.EditorAssetLibrary.list_assets("/Game/MilSim/Data", recursive=True, include_folder=False)
    changed_assets = 0
    for path in paths:
        asset = unreal.EditorAssetLibrary.load_asset(path)
        if not isinstance(asset, unreal.MilStructureDefinition):
            continue
        half = asset.get_editor_property("half_extent")
        slots = list(asset.get_editor_property("slots"))
        if not slots:
            continue
        moved = 0
        for slot in slots:
            kind = slot.get_editor_property("kind")
            if kind not in (unreal.MilSlotKind.WINDOW, unreal.MilSlotKind.DOOR):
                continue
            offset = slot.get_editor_property("offset")
            if abs(offset.x) <= half.x and abs(offset.y) <= half.y:
                continue    # liegt schon im Grundriss
            nx, ny = wall_normal(offset.x, offset.y, half.x, half.y)
            inset = DOOR_INSET if kind == unreal.MilSlotKind.DOOR else WINDOW_INSET
            # auf die Wand projizieren (laengs der Wand bleibt der Platz, wo er war), dann nach innen
            wall_x = (half.x * nx) if nx != 0.0 else max(-half.x, min(half.x, offset.x))
            wall_y = (half.y * ny) if ny != 0.0 else max(-half.y, min(half.y, offset.y))
            slot.set_editor_property("offset", unreal.Vector2D(wall_x - nx * inset, wall_y - ny * inset))
            slot.set_editor_property("yaw", math.degrees(math.atan2(ny, nx)))
            moved += 1
        if moved == 0:
            continue
        asset.set_editor_property("slots", slots)
        unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
        changed_assets += 1
        log("{}: {} von {} Plaetzen nach innen geholt".format(asset.get_name(), moved, len(slots)))
    log("{} Gebaeude geaendert".format(changed_assets))


main()
