"""Kapitel FW (FW-M3): Gut Beton anlegen und in Fahrzeuge und Depots eintragen (Entscheidung des Benutzers 2026-11-13:
Beton ist ein eigenes Versorgungsgut, Holz bleibt das bisherige Baumaterial).

- DA_Supply_Concrete: Beton, Einheit 50 kg / 0,02 m^3 (Fertigteile und Sackware; PLATZHALTER-Werte)
- Transport-Lkw: Beton zugelassen (keine Sollbeladung - der Lkw ist mit Munition und Baumaterial schon gut belegt)
- Pionier-Lkw: Beton zugelassen, Sollbeladung 15 Einheiten (750 kg; mit 60 Einheiten Baumaterial 2250 von 2500 kg)
- Depots der vorhandenen Testkarten: Startbestand Beton (wie add_build_material.py; nur ergaenzen)

Idempotent: Vorhandenes wird nicht doppelt eingetragen, andere Gueter und Actors bleiben unberuehrt. Die Skripte
create_logistics_content.py und add_engineer_truck.py fuehren Beton ebenfalls, damit ein Neuaufbau dasselbe ergibt.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_concrete.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
CONCRETE = "MilSim.Supply.Concrete"
SUPPLY = "/Game/MilSim/Data/Supply/DA_Supply_Concrete"
VEHICLES = "/Game/MilSim/Data/Vehicles/"
# (Fahrzeug, Sollbeladung Beton oder 0)
TRUCKS = [("DA_Vehicle_SupplyTruck", 0.0), ("DA_Vehicle_EngineerTruck", 15.0)]
# (Karte, Startbestand Beton je Depot)
MAPS = [
    ("/Game/MilSim/Maps/L_Logistics_Test", 300.0),
    ("/Game/MilSim/Maps/L_Land_Test", 200.0),
]


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def supply_definition():
    if eal.does_asset_exist(SUPPLY):
        asset = eal.load_asset(SUPPLY)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.MilSupplyDefinition)
        asset = asset_tools.create_asset("DA_Supply_Concrete", "/Game/MilSim/Data/Supply", unreal.MilSupplyDefinition, factory)
    asset.set_editor_property("supply", make_tag(CONCRETE))
    asset.set_editor_property("display_name", "Beton")
    asset.set_editor_property("unit_name", "Einheit")
    asset.set_editor_property("weight_kg", 50.0)
    asset.set_editor_property("volume_m3", 0.02)
    eal.save_loaded_asset(asset, only_if_is_dirty=False)
    log("Gueterart DA_Supply_Concrete: Beton (50 kg/Einheit)")


def trucks():
    tag = make_tag(CONCRETE)
    for name, load in TRUCKS:
        path = VEHICLES + name
        if not eal.does_asset_exist(path):
            log("Fahrzeug fehlt, uebersprungen: " + path)
            continue
        truck = eal.load_asset(path)
        cargo = truck.get_editor_property("cargo")
        allowed = cargo.get_editor_property("allowed_supplies")
        result = unreal.GameplayTagLibrary.add_gameplay_tag(allowed, tag)
        if result is not None:
            allowed = result
        cargo.set_editor_property("allowed_supplies", allowed)
        if load > 0:
            items = [i for i in cargo.get_editor_property("initial_cargo") if i.get_editor_property("supply") != tag]
            entry = unreal.MilInventoryItem()
            entry.set_editor_property("supply", tag)
            entry.set_editor_property("amount", load)
            items.append(entry)
            cargo.set_editor_property("initial_cargo", items)
        truck.set_editor_property("cargo", cargo)
        eal.save_loaded_asset(truck, only_if_is_dirty=False)
        log("{}: Beton zugelassen, Sollbeladung {:.0f}".format(name, load))


def depots():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    tag = make_tag(CONCRETE)
    for map_path, amount in MAPS:
        if not eal.does_asset_exist(map_path):
            log("Karte fehlt, uebersprungen: " + map_path)
            continue
        les.load_level(map_path)
        changed = 0
        for actor in eas.get_all_level_actors():
            if not isinstance(actor, unreal.MilDepotActor):
                continue
            stock = list(actor.get_editor_property("start_stock"))
            if any(i.get_editor_property("supply") == tag for i in stock):
                continue
            entry = unreal.MilInventoryItem()
            entry.set_editor_property("supply", tag)
            entry.set_editor_property("amount", amount)
            stock.append(entry)
            actor.set_editor_property("start_stock", stock)
            changed += 1
        if changed > 0:
            les.save_current_level()
        log("{}: {} Depot(s) mit Beton ergaenzt".format(map_path, changed))


supply_definition()
trucks()
depots()
log("Beton (FW-M3) eingetragen")
