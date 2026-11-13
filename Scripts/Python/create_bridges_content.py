"""Kapitel BR (Bruecken, docs/CONCEPT_BRIDGES.md): Brueckenarten nach Spannweite als Daten.

Abgeleitet von DA_Terrain_Bridge (Strassenbruecke 24 m, 30 t): gleiche Art (Uebergang entlang X, Traglast), andere
Laenge, Breite, Last und Haltbarkeit. Der Generator waehlt die kuerzeste Bruecke, die das Wasser ueberspannt.

| Asset | Laenge x Breite | Last | Tag |
|---|---|---|---|
| DA_Terrain_BridgeShort | 16 x 5 m | 16 t | MilSim.Structure.BridgeShort |
| DA_Terrain_Bridge (vorhanden) | 24 x 6 m | 30 t | MilSim.Structure.Bridge |
| DA_Terrain_BridgeLong | 48 x 8 m | 60 t | MilSim.Structure.BridgeLong |
| DA_Terrain_BridgeRiver | 90 x 10 m | 70 t | MilSim.Structure.BridgeRiver |

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_bridges_content.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import unreal

ROOT = "/Game/MilSim/Data/Structures"
BASE = ROOT + "/DA_Terrain_Bridge"
BRIDGES = [
    ("DA_Terrain_BridgeShort", "MilSim.Structure.BridgeShort", "Feldwegbruecke (16 t)", (8.0, 2.5), 16.0, 2000.0),
    ("DA_Terrain_BridgeLong", "MilSim.Structure.BridgeLong", "Lange Strassenbruecke (60 t)", (24.0, 4.0), 60.0, 6000.0),
    ("DA_Terrain_BridgeRiver", "MilSim.Structure.BridgeRiver", "Strombruecke (70 t)", (45.0, 5.0), 70.0, 9000.0),
]

eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim Bruecken] " + msg)


def main():
    if not eal.does_asset_exist(BASE):
        raise RuntimeError("DA_Terrain_Bridge fehlt (create_structures_content.py)")
    for name, tag, display, half, load, health in BRIDGES:
        path = ROOT + "/" + name
        asset = eal.load_asset(path) if eal.does_asset_exist(path) else eal.duplicate_asset(BASE, path)
        if asset is None:
            raise RuntimeError("konnte nicht anlegen: " + path)
        asset.set_editor_property("structure_type", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("half_extent", unreal.Vector2D(half[0] * 100.0, half[1] * 100.0))
        asset.set_editor_property("bridge_load_tons", load)
        asset.set_editor_property("max_health", health)
        if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError("nicht gespeichert: " + path)
        log("{}: {} x {} m, {} t".format(name, half[0] * 2, half[1] * 2, load))


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


main()
