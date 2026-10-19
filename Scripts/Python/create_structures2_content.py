"""Legt die Inhalte des Kapitels H2 Strukturen an (idempotent, PLATZHALTER-Werte, docs/CONCEPT_STRUCTURES2.md).

H2-M2: Furt (DA_Terrain_Ford) - Wasser im Grundriss fuer Infanterie und Landfahrzeuge passierbar (langsam).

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


def main():
    create_ford()


main()
