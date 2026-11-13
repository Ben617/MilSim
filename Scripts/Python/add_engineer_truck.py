"""Pionier-Lkw anlegen und der Pioniergruppe zuweisen (Entscheidung des Benutzers 2026-11-09).

Gezielter Eingriff statt Neulauf von create_land_content.py / create_organizations_content.py: die
wuerden alle Landfahrzeuge bzw. alle Gliederungen neu schreiben. Dieselben Werte stehen dort und in
Scripts/Data/organizations.json, damit eine spaetere Neuerzeugung dasselbe ergibt.

Idempotent. Aendert genau zwei Assets: DA_Vehicle_EngineerTruck (neu, Kopie des Truppentransport-Lkw
mit Laderaum) und DA_Org_PiGrp (Fahrzeugplatz). PiZg, PiKp und PiBtl bestehen aus Pioniergruppen und
erben den Lkw.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_engineer_truck.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
VEHICLES = "/Game/MilSim/Data/Vehicles/"
SRC = VEHICLES + "DA_Vehicle_Truck"
DST = VEHICLES + "DA_Vehicle_EngineerTruck"
GROUP = "/Game/MilSim/Data/Organizations/DA_Org_PiGrp"

ALLOWED = ["MilSim.Supply.BuildMaterial", "MilSim.Supply.Concrete", "MilSim.Supply.Explosives",
           "MilSim.Supply.Mines.AntiTank", "MilSim.Supply.Mines.AntiPersonnel"]
LOAD = [("MilSim.Supply.BuildMaterial", 60.0), ("MilSim.Supply.Concrete", 15.0)]   # Beton: FW-M3


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def main():
    if not eal.does_asset_exist(DST):
        log("Erzeuge " + DST)
        eal.duplicate_asset(SRC, DST)
    truck = eal.load_asset(DST)
    truck.set_editor_property("display_name", unreal.Text("Pionier-Lkw (Platzhalter)"))
    cargo = truck.get_editor_property("cargo")
    cargo.set_editor_property("capacity_kg", 2500.0)
    cargo.set_editor_property("capacity_m3", 10.0)
    allowed = cargo.get_editor_property("allowed_supplies")
    for name in ALLOWED:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(allowed, make_tag(name))
        if result is not None:
            allowed = result
    cargo.set_editor_property("allowed_supplies", allowed)
    own = set(n for n, _ in LOAD)
    items = [i for i in cargo.get_editor_property("initial_cargo")
             if str(unreal.GameplayTagLibrary.get_tag_name(i.get_editor_property("supply"))) not in own]
    for name, amount in LOAD:
        entry = unreal.MilInventoryItem()
        entry.set_editor_property("supply", make_tag(name))
        entry.set_editor_property("amount", amount)
        items.append(entry)
    cargo.set_editor_property("initial_cargo", items)
    truck.set_editor_property("cargo", cargo)
    eal.save_asset(DST)
    log("Pionier-Lkw: 2500 kg / 10 m3, 60 Einheiten Baumaterial")

    group = eal.load_asset(GROUP)
    slots = list(group.get_editor_property("vehicles"))
    changed = 0
    for slot in slots:
        current = slot.get_editor_property("vehicle")
        if current and current.get_name() == "DA_Vehicle_Truck":
            slot.set_editor_property("vehicle", truck)
            changed += 1
    if changed:
        group.set_editor_property("vehicles", slots)
        eal.save_asset(GROUP)
    log("DA_Org_PiGrp: {} Fahrzeugplatz/-plaetze auf den Pionier-Lkw umgestellt".format(changed))


main()
