"""Legt die Gueterarten der Logistik an (Phase 6, P6-M1; idempotent, docs/CONCEPT_PHASE6.md §3).

Je Gueterart ein UMilSupplyDefinition-Asset unter /Game/MilSim/Data/Supply mit Gewicht/Volumen je Einheit und der
Zuordnung zu Munitionsarten (MilSim.Ammo.*) bzw. Waffenkategorien der Zusatzwaffen. PLATZHALTER-Werte.

Voraussetzung: create_phase5_content.py, create_equipment_content.py, create_firesupport_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_logistics_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
SUPPLY_FOLDER = DATA_ROOT + "/Supply"
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def make_tags(names):
    container = unreal.GameplayTagContainer()
    for name in names:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(name))
        if result is not None:
            container = result
    return container


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


# (Asset, Tag, Name, Einheit, kg je Einheit, m^3 je Einheit, Munitionsarten, Waffenkategorien)
SUPPLIES = [
    ("DA_Supply_AmmoRifle", "MilSim.Supply.Ammo.Rifle", "Gewehr-/MG-Munition", "Schuss", 0.025, 0.00001, ["MilSim.Ammo.Rifle"], []),
    ("DA_Supply_AmmoVehicleMG", "MilSim.Supply.Ammo.VehicleMG", "Fahrzeug-MG-Munition", "Schuss", 0.03, 0.000012, ["MilSim.Ammo.Ball"], []),
    ("DA_Supply_AmmoGrenade", "MilSim.Supply.Ammo.Grenade", "Handgranaten", "Stueck", 0.6, 0.0008, [], ["MilSim.WeaponClass.Grenade"]),
    ("DA_Supply_AmmoAntiTank", "MilSim.Supply.Ammo.AntiTank", "Panzerfaust", "Stueck", 5.0, 0.012, [], ["MilSim.WeaponClass.AntiTank"]),
    ("DA_Supply_AmmoLauncher", "MilSim.Supply.Ammo.Launcher", "40-mm-/Signal-/Leuchtpatronen", "Stueck", 0.25, 0.0003, [],
     ["MilSim.WeaponClass.GrenadeLauncher", "MilSim.WeaponClass.Signal", "MilSim.WeaponClass.Flare"]),
    ("DA_Supply_AmmoMortar", "MilSim.Supply.Ammo.Mortar", "Moersergranaten", "Stueck", 2.5, 0.004, ["MilSim.Ammo.Mortar"], ["MilSim.WeaponClass.Mortar"]),
    ("DA_Supply_AmmoArtillery", "MilSim.Supply.Ammo.Artillery", "Geschuetzmunition", "Schuss", 20.0, 0.02, ["MilSim.Ammo.HE"], ["MilSim.WeaponClass.Artillery"]),
    ("DA_Supply_Fuel", "MilSim.Supply.Fuel", "Kraftstoff", "Liter", 0.85, 0.001, [], []),
    ("DA_Supply_SpareParts", "MilSim.Supply.SpareParts", "Ersatzteile", "Stueck", 10.0, 0.02, [], []),
    ("DA_Supply_Explosives", "MilSim.Supply.Explosives", "Sprengmittel", "kg", 1.0, 0.001, [], ["MilSim.WeaponClass.Explosive"]),
    ("DA_Supply_BuildMaterial", "MilSim.Supply.BuildMaterial", "Baumaterial", "Einheit", 25.0, 0.05, [], []),
]


def main():
    for asset_name, tag, name, unit, kg, m3, ammo, classes in SUPPLIES:
        asset = get_or_create(SUPPLY_FOLDER, asset_name, unreal.MilSupplyDefinition)
        asset.set_editor_property("supply", make_tag(tag))
        asset.set_editor_property("display_name", name)
        asset.set_editor_property("unit_name", unit)
        asset.set_editor_property("weight_kg", kg)
        asset.set_editor_property("volume_m3", m3)
        asset.set_editor_property("ammo_types", make_tags(ammo))
        asset.set_editor_property("weapon_classes", make_tags(classes))
        save(asset)
        log("Gueterart {}: {} ({} kg/{})".format(asset_name, tag, kg, unit))
    log("Logistik-Inhalte (P6-M1) fertig")


main()
