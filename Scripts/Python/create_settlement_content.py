"""Legt die Ortschaftsbausteine des Kapitels Strukturen an (H-M6, idempotent). PLATZHALTER.

Je Baustein ein UMilSettlementBlock unter /Game/MilSim/Data/Settlements (DA_Settlement_*): Gebaeude/Gelaende mit relativer Lage
(X vorn, Y rechts, cm, Grad) und Strassenstreifen. Bausteine: Strassenzug, Kreuzung, Dorfkern, Gehoeft, Industriegebiet,
Brueckenstelle (nur Bruecken; das Wasser legt die Karte an).

Voraussetzung: create_structures_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_settlement_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
FOLDER = DATA_ROOT + "/Settlements"
STRUCT = DATA_ROOT + "/Structures/"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def load(name):
    asset = eal.load_asset(STRUCT + name)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + name)
    return asset


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        log("Aktualisiere " + path)
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def entry(structure, x, y, yaw=0.0):
    e = unreal.MilSettlementEntry()
    e.set_editor_property("structure", load(structure))
    e.set_editor_property("offset", unreal.Vector2D(x * 100.0, y * 100.0))
    e.set_editor_property("yaw", yaw)
    return e


def road(x, y, hx, hy, yaw=0.0):
    r = unreal.MilSettlementRoad()
    r.set_editor_property("offset", unreal.Vector2D(x * 100.0, y * 100.0))
    r.set_editor_property("half_extent", unreal.Vector2D(hx * 100.0, hy * 100.0))
    r.set_editor_property("yaw", yaw)
    return r


# Masse in Metern; Strassen laengs X. Gebaeude mit der Front (X) zur Strasse.
BLOCKS = {
    "DA_Settlement_Street": ("Strassenzug", (45.0, 25.0),
        [entry("DA_Building_House", -30, -14, 90), entry("DA_Building_House", -10, -14, 90), entry("DA_Building_Rowhouse", 8, -13, 90),
         # Reihenhaus ist um 90 Grad gedreht 10 m lang: bei 16 m stand es 2 m im Nachbarn und fiel beim
         # Setzen weg (Spieltest 2026-11-02). Bei 18 m stossen die beiden aneinander, wie Reihenhaeuser sollen.
         entry("DA_Building_Rowhouse", 18, -13, 90), entry("DA_Building_House", 32, -14, 90),
         entry("DA_Building_House", -30, 14, -90), entry("DA_Building_Apartment", -2, 15, -90), entry("DA_Building_House", 30, 14, -90),
         entry("DA_Terrain_Hedge", -20, -22, 90), entry("DA_Terrain_WallLow", 20, 22, 90)],
        [road(0, 0, 45, 3)]),
    "DA_Settlement_Crossing": ("Kreuzung", (35.0, 35.0),
        [entry("DA_Building_Apartment", -20, -20, 45), entry("DA_Building_House", 20, -20, 135), entry("DA_Building_FuelStation", 20, 20, -135),
         entry("DA_Building_House", -20, 20, -45)],
        [road(0, 0, 35, 3), road(0, 0, 3, 35)]),
    # Spieltest-Befund S3-7: Gequert wurde die eigene Ortsstrasse (Band y -19..-13 bzw. 13..19). Das
    # Mehrfamilienhaus steht quer und ist damit 20 m tief - bei y -25 lag es 4 m im Band, das Bauernhaus
    # bei y 25 noch 1,5 m. Die niedrige Mauer stand mitten auf der noerdlichen Strasse.
    "DA_Settlement_Village": ("Dorfkern", (45.0, 40.0),
        [entry("DA_Building_Church", 0, 0, 0), entry("DA_Building_Apartment", -30, -30, 90), entry("DA_Building_House", 0, -28, 90),
         entry("DA_Building_House", 30, -25, 90), entry("DA_Building_Farmhouse", -30, 28, -90), entry("DA_Building_House", 30, 25, -90),
         entry("DA_Terrain_WallLow", 0, 11, 90)],
        [road(0, -16, 45, 3), road(0, 16, 45, 3)]),
    "DA_Settlement_Farm": ("Gehoeft", (30.0, 25.0),
        [entry("DA_Building_Farmhouse", -10, 0, 0), entry("DA_Building_Barn", 15, 5, 90), entry("DA_Terrain_WallLow", -10, -15, 90),
         entry("DA_Terrain_WallLow", 0, -15, 90), entry("DA_Terrain_Hedge", 25, -15, 90), entry("DA_Terrain_Fence", 25, 20, 90)],
        [road(-25, 0, 3, 25)]),
    "DA_Settlement_Industry": ("Industriegebiet", (55.0, 35.0),
        [entry("DA_Building_Industry", -15, 0, 0), entry("DA_Building_Warehouse", 35, -12, 0), entry("DA_Terrain_Fence", 50, 25, 0),
         entry("DA_Terrain_WallHigh", 35, 15, 90)],
        [road(0, -30, 55, 3)]),
    "DA_Settlement_BridgeSite": ("Brueckenstelle", (15.0, 30.0),
        [entry("DA_Terrain_Bridge", 0, 0, 0), entry("DA_Terrain_Footbridge", 0, 25, 0)],
        [road(-20, 0, 8, 3), road(20, 0, 8, 3)]),
}


def main():
    for name, (display, half, entries, roads) in BLOCKS.items():
        asset = get_or_create(FOLDER, name, unreal.MilSettlementBlock)
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("entries", entries)
        asset.set_editor_property("roads", roads)
        asset.set_editor_property("half_extent", unreal.Vector2D(half[0] * 100.0, half[1] * 100.0))
        if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError("Speichern fehlgeschlagen: " + name)
        log("Baustein {}: {} Bauwerke, {} Strassen".format(display, len(entries), len(roads)))
    log("Ortschaftsbausteine (H-M6) fertig")


main()
