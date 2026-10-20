"""Legt die Inhalte des Kapitels H2 Strukturen an (idempotent, PLATZHALTER-Werte, docs/CONCEPT_STRUCTURES2.md).

H2-M2: Furt (DA_Terrain_Ford) - Wasser im Grundriss fuer Infanterie und Landfahrzeuge passierbar (langsam).
H2-M3: Gebaeudegenerator - Vorgaben (Raumgroesse, Halle, Fenster, Innen-/Dachplaetze) fuer die zehn vorhandenen Gebaeudetypen; ihre Plaetze
       bleiben wie von create_structures_content.py erzeugt.
H2-M6: Brand - Entzuendlichkeit je Gebaeude- bzw. Gelaendetyp (Holz hoch, Beton niedrig).

Voraussetzung: create_structures_content.py (DA_Terrain_Bridge).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_structures2_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + path)
    return asset


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# ---------------------------------------------------------------- H2-M2 Gewaesser

def create_ford():
    path = DATA_ROOT + "/Structures/DA_Terrain_Ford"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Structures/DA_Terrain_Bridge", path)
    ford = load(path)
    ford.set_editor_property("structure_type", make_tag("MilSim.Structure.Ford"))
    ford.set_editor_property("display_name", unreal.Text("Furt"))
    ford.set_editor_property("half_extent", unreal.Vector2D(1200.0, 400.0))
    ford.set_editor_property("height", 10.0)
    ford.set_editor_property("bridge_load_tons", 0.0)
    ford.set_editor_property("ford", True)
    ford.set_editor_property("vehicle_speed_factor", 0.4)
    ford.set_editor_property("concealment_factor", 1.0)
    ford.set_editor_property("slots", [])
    ford.set_editor_property("max_health", 1000000.0)  # nicht zerstoerbar (Gelaende)
    ford.set_editor_property("placeholder_color", unreal.LinearColor(0.35, 0.45, 0.5, 1.0))
    save(ford)
    log("Furt angelegt")


# ---------------------------------------------------------------- H2-M3 Gebaeudegenerator

# (Asset, Raumgroesse m, Halle, maximale Fenster je Geschoss, Innenplaetze je Geschoss, Dachplaetze) - wie BUILDINGS in create_structures_content.py
BUILDING_PRESETS = [
    ("DA_Building_House", 4.0, False, 8, 2, 2),
    ("DA_Building_Rowhouse", 3.0, False, 4, 1, 1),
    ("DA_Building_Apartment", 5.0, False, 12, 3, 4),
    ("DA_Building_Highrise", 6.0, False, 8, 2, 4),
    ("DA_Building_Warehouse", 8.0, True, 10, 6, 0),
    ("DA_Building_Farmhouse", 4.0, False, 8, 2, 2),
    ("DA_Building_Barn", 6.0, True, 6, 4, 0),
    ("DA_Building_Church", 6.0, True, 8, 6, 2),
    ("DA_Building_Industry", 10.0, False, 12, 6, 4),
    ("DA_Building_FuelStation", 4.0, False, 4, 2, 0),
]


def building_params(room, open_plan, windows, interior, roof):
    p = unreal.MilBuildingParams()
    p.set_editor_property("room_size", room * 100.0)
    p.set_editor_property("open_plan", open_plan)
    p.set_editor_property("window_spacing", 400.0)
    p.set_editor_property("max_windows_per_floor", windows)
    p.set_editor_property("interior_per_floor", interior)
    p.set_editor_property("roof_slots", roof)
    return p


def create_building_presets():
    for name, room, open_plan, windows, interior, roof in BUILDING_PRESETS:
        asset = load(DATA_ROOT + "/Structures/" + name)
        asset.set_editor_property("generator", building_params(room, open_plan, windows, interior, roof))
        save(asset)
        log("Generator-Vorgabe {}".format(name))


# ---------------------------------------------------------------- H2-M6 Brand

FLAMMABILITY = {
    "DA_Building_House": 0.25, "DA_Building_Rowhouse": 0.25, "DA_Building_Apartment": 0.08, "DA_Building_Highrise": 0.03,
    "DA_Building_Warehouse": 0.2, "DA_Building_Farmhouse": 0.35, "DA_Building_Barn": 0.7, "DA_Building_Church": 0.1,
    "DA_Building_Industry": 0.1, "DA_Building_FuelStation": 0.6, "DA_Terrain_Woods": 0.3, "DA_Terrain_Hedge": 0.2,
}


def set_flammability():
    for name, value in FLAMMABILITY.items():
        asset = load(DATA_ROOT + "/Structures/" + name)
        asset.set_editor_property("flammability", value)
        save(asset)
        log("Entzuendlichkeit {}: {}".format(name, value))


def main():
    create_ford()
    create_building_presets()
    set_flammability()


main()
