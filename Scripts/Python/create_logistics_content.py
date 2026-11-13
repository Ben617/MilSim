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
    ("DA_Supply_Concrete", "MilSim.Supply.Concrete", "Beton", "Einheit", 50.0, 0.02, [], []),   # FW-M3 (add_concrete.py)
]


def seat(name, role, exit_offset=(0.0, 0.0), seconds=2.0):
    s = unreal.MilVehicleSeatDef()
    s.set_editor_property("display_name", unreal.Text(name))
    s.set_editor_property("role", make_tag(role))
    s.set_editor_property("weapon_station", -1)
    s.set_editor_property("exit_offset", unreal.Vector2D(exit_offset[0], exit_offset[1]))
    s.set_editor_property("mount_seconds", seconds)
    return s


def zone(tag, health, weight):
    z = unreal.MilVehicleZoneDef()
    z.set_editor_property("zone", make_tag(tag))
    z.set_editor_property("max_health", health)
    z.set_editor_property("hit_weight", weight)
    return z


def item(tag, amount):
    i = unreal.MilInventoryItem()
    i.set_editor_property("supply", make_tag(tag))
    i.set_editor_property("amount", float(amount))
    return i


# (Asset, Name, Laderaum kg, m^3, zulaessige Gueter, Sollbeladung)
SUPPLY_VEHICLES = [
    ("DA_Vehicle_SupplyTruck", "Transport-Lkw (Platzhalter)", 5000.0, 20.0,
     ["MilSim.Supply.Ammo.Rifle", "MilSim.Supply.Ammo.VehicleMG", "MilSim.Supply.Ammo.Grenade", "MilSim.Supply.Ammo.AntiTank",
      "MilSim.Supply.Ammo.Launcher", "MilSim.Supply.Ammo.Mortar", "MilSim.Supply.Ammo.Artillery", "MilSim.Supply.SpareParts",
      "MilSim.Supply.Explosives", "MilSim.Supply.BuildMaterial", "MilSim.Supply.Concrete"],
     [("MilSim.Supply.Ammo.Rifle", 30000), ("MilSim.Supply.Ammo.VehicleMG", 8000), ("MilSim.Supply.Ammo.Grenade", 200),
      ("MilSim.Supply.Ammo.AntiTank", 40), ("MilSim.Supply.Ammo.Launcher", 200), ("MilSim.Supply.Ammo.Mortar", 120),
      ("MilSim.Supply.SpareParts", 40),
      # Baumaterial (Entscheidung des Benutzers 2026-11-05): ohne das bleibt jede Baustelle mit
      # Materialbedarf ewig bei 0 % stehen. 80 Einheiten = 2000 kg / 4 m^3; der Lkw traegt 5000 kg /
      # 20 m^3 und ist sonst bei ~2060 kg / ~2,4 m^3, es wird also nichts verdraengt.
      # Reicht fuer zwei Bunker (40) oder zwanzig Sandsackstellungen (4).
      ("MilSim.Supply.BuildMaterial", 80)]),
    ("DA_Vehicle_FuelTruck", "Tank-Lkw (Platzhalter)", 5100.0, 6.0, ["MilSim.Supply.Fuel"], [("MilSim.Supply.Fuel", 6000)]),
    ("DA_Vehicle_Workshop", "Werkstattwagen (Platzhalter)", 1000.0, 6.0, ["MilSim.Supply.SpareParts"], [("MilSim.Supply.SpareParts", 100)]),
]


def create_supply_vehicles():
    """Nachschubfahrzeuge (P6-M3) aus dem Jeep abgeleitet: Lkw-Abmessungen, zwei Sitze, keine Bewaffnung, Laderaum."""
    jeep_path = DATA_ROOT + "/Vehicles/DA_Vehicle_Jeep"
    for asset_name, name, kg, m3, allowed, profile in SUPPLY_VEHICLES:
        path = DATA_ROOT + "/Vehicles/" + asset_name
        if not eal.does_asset_exist(path):
            log("Erzeuge " + path)
            eal.duplicate_asset(jeep_path, path)
        vehicle = eal.load_asset(path)
        vehicle.set_editor_property("display_name", unreal.Text(name))
        vehicle.set_editor_property("dimensions", unreal.Vector(800.0, 250.0, 300.0))
        movement = vehicle.get_editor_property("movement")
        movement.set_editor_property("max_speed", 2200.0)       # ~80 km/h
        movement.set_editor_property("cruise_speed", 1000.0)
        movement.set_editor_property("acceleration", 200.0)
        movement.set_editor_property("turn_radius", 1100.0)
        vehicle.set_editor_property("movement", movement)
        fuel = vehicle.get_editor_property("fuel")
        fuel.set_editor_property("capacity", 200.0)
        fuel.set_editor_property("consumption_per_km", 0.3)
        vehicle.set_editor_property("fuel", fuel)
        vehicle.set_editor_property("seats", [
            seat("Kraftfahrer", "MilSim.SeatRole.Driver", exit_offset=(150.0, -250.0)),
            seat("Beifahrer", "MilSim.SeatRole.Commander", exit_offset=(150.0, 250.0)),
        ])
        vehicle.set_editor_property("zones", [
            zone("MilSim.VehicleZone.Mobility", 200.0, 3.0),
            zone("MilSim.VehicleZone.Hull", 400.0, 5.0),
            zone("MilSim.VehicleZone.Crew", 100.0, 1.0),
            zone("MilSim.VehicleZone.Fuel", 80.0, 1.0),
        ])
        vehicle.set_editor_property("weapon_stations", [])
        # Den VORHANDENEN Laderaum weiterverwenden, nicht einen neuen anlegen: create_deferred_content.py
        # traegt Panzer- und Schuetzenminen in denselben Laderaum ein. Ein neuer, leerer Laderaum hat sie
        # am 2026-11-05 geloescht und MilSim.Game.Integration.{AIMines, LayMines} zum Scheitern gebracht -
        # die Pionier-KI fand keine Minen mehr. So spielt die Reihenfolge der Inhaltsskripte keine Rolle.
        cargo = vehicle.get_editor_property("cargo")
        cargo.set_editor_property("capacity_kg", kg)
        cargo.set_editor_property("capacity_m3", m3)

        # Zugelassene Gueter: die eigenen dazu, fremde behalten
        allowed_tags = cargo.get_editor_property("allowed_supplies")
        for tag_name in allowed:
            result = unreal.GameplayTagLibrary.add_gameplay_tag(allowed_tags, make_tag(tag_name))
            if result is not None:
                allowed_tags = result
        cargo.set_editor_property("allowed_supplies", allowed_tags)

        # Sollbeladung: eigene Gueter setzen, fremde behalten
        own = set(t for t, _ in profile)
        kept = [i for i in cargo.get_editor_property("initial_cargo")
                if str(unreal.GameplayTagLibrary.get_tag_name(i.get_editor_property("supply"))) not in own]
        for i in kept:
            log("  Fremdes Gut bleibt: {} ({:.0f})".format(
                unreal.GameplayTagLibrary.get_tag_name(i.get_editor_property("supply")),
                i.get_editor_property("amount")))
        cargo.set_editor_property("initial_cargo", kept + [item(t, a) for t, a in profile])
        vehicle.set_editor_property("cargo", cargo)
        save(vehicle)
        log("Nachschubfahrzeug {} ({} kg)".format(asset_name, kg))


def unit_slot(unit_asset, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def create_units_and_teams():
    """P6-M4/P6-M5: Kraftfahrer, Instandsetzer (Faehigkeit Repair); Logistiktrupp und Instandsetzungstrupp mit Fahrzeugen."""
    U = DATA_ROOT + "/Units/"
    units = {}
    for name, display, abilities in [("DA_Unit_Driver", "Kraftfahrer", []), ("DA_Unit_Repairer", "Instandsetzer", ["MilSim.Ability.Repair"])]:
        path = U + name
        if not eal.does_asset_exist(path):
            log("Erzeuge " + path)
            eal.duplicate_asset(U + "DA_Unit_Rifleman", path)
        unit = eal.load_asset(path)
        unit.set_editor_property("display_name", unreal.Text(display))
        unit.set_editor_property("abilities", make_tags(abilities))
        unit.set_editor_property("magazine_count", 4)
        unit.set_editor_property("grenade_count", 0)
        unit.set_editor_property("secondary_weapon", None)
        unit.set_editor_property("secondary_ammo", 0)
        save(unit)
        units[name] = unit
    leader = eal.load_asset(U + "DA_Unit_Leader")
    fireteam = eal.load_asset(DATA_ROOT + "/Organizations/DA_Org_Fireteam")
    V = DATA_ROOT + "/Vehicles/"
    for name, display, member, role, vehicles, doctrine in [
        ("DA_Org_TeamLogistics", "Logistiktrupp", units["DA_Unit_Driver"], "MilSim.Role.Driver", ["DA_Vehicle_SupplyTruck", "DA_Vehicle_FuelTruck"], "MilSim.OrgRole.Logistics"),
        ("DA_Org_TeamMaintenance", "Instandsetzungstrupp", units["DA_Unit_Repairer"], "MilSim.Role.Repairer", ["DA_Vehicle_Workshop"], "MilSim.OrgRole.Maintenance"),
    ]:
        asset = get_or_create(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
        asset.set_editor_property("echelon", fireteam.get_editor_property("echelon"))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("units", [unit_slot(leader, "MilSim.Role.Leader", 1, True), unit_slot(member, role, 2, False)])
        asset.set_editor_property("children", [])
        slots = []
        for vehicle in vehicles:
            slot = unreal.MilOrgTemplateVehicleSlot()
            slot.set_editor_property("vehicle", eal.load_asset(V + vehicle))
            slot.set_editor_property("count", 1)
            slots.append(slot)
        asset.set_editor_property("vehicles", slots)
        asset.set_editor_property("doctrine_role", make_tag(doctrine))
        save(asset)
        log("Template {} ({})".format(name, display))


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
    create_supply_vehicles()
    create_units_and_teams()
    log("Logistik-Inhalte (P6-M1/P6-M3) fertig")


main()
