"""Legt Moerser und Feldgeschuetz an (Kapitel Ausruestung und Spezialisierung, E-M8; idempotent, docs/CONCEPT_EQUIPMENT.md §3.7).

Moerser: Zusatzwaffe des Moerserschuetzen (Steilfeuer nur auf Feueranforderung, Aufbau 15 s, Bedienung 2 Soldaten mit
MilSim.Ability.Mortar); Ladeschuetze als eigene Einheit. Feldgeschuetz: Fahrzeug ohne Fahrer mit einer Waffenstation
(Steilfeuer), Richtschuetzensitz nur fuer Artilleristen. PLATZHALTER-Werte.

Voraussetzung: create_phase5_content.py, create_equipment_content.py, create_specialization_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_firesupport_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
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


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + path)
    return asset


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


def indirect_weapon(name, display, weapon_class, ammo_type, stats_values, secondary_values):
    weapon = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    weapon.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + weapon_class))
    stats.set_editor_property("ammo_type", make_tag(ammo_type))
    for key, value in stats_values.items():
        stats.set_editor_property(key, value)
    weapon.set_editor_property("stats", stats)
    secondary = unreal.MilSecondaryWeaponParams()
    secondary.set_editor_property("effect", unreal.MilSecondaryEffect.FRAGMENTATION)
    secondary.set_editor_property("indirect", True)
    secondary.set_editor_property("auto_use", False)
    for key, value in secondary_values.items():
        secondary.set_editor_property(key, value)
    weapon.set_editor_property("secondary", secondary)
    save(weapon)
    log("Steilfeuerwaffe {} ({})".format(name, display))
    return weapon


def create_weapons():
    # Moerser: 150 m/s (hoechstens ~2,3 km), steile Bahn, Mindestschussweite 80 m; Sprengwirkung 15 m
    mortar = indirect_weapon("DA_Weapon_Mortar", "Moerser (Platzhalter)", "Mortar", "MilSim.Ammo.Mortar",
                             {"effective_range": 200000.0, "max_range": 220000.0, "dispersion_degrees": 1.2, "muzzle_velocity": 15000.0,
                              "damage": 0.0, "penetration": 10.0, "shot_noise_range": 150000.0, "magazine_capacity": 1, "burst_length": 1},
                             {"high_arc": True, "blast_radius": 1500.0, "lethal_radius": 400.0, "blast_damage": 110.0, "fragment_penetration": 3.0,
                              "fire_mission_rounds": 4, "min_range": 8000.0, "setup_seconds": 15.0, "required_crew": 2,
                              "crew_ability": make_tag("MilSim.Ability.Mortar"), "call_range": 30000.0, "cooldown": 4.0})
    # Feldgeschuetz: 400 m/s, flache Bahn (indirekt ueber Deckung erst auf Entfernung), Sprengwirkung 25 m
    gun = indirect_weapon("DA_Weapon_FieldGun", "Feldgeschuetz (Platzhalter)", "Artillery", "MilSim.Ammo.HE",
                          {"effective_range": 1000000.0, "max_range": 1200000.0, "dispersion_degrees": 0.25, "muzzle_velocity": 40000.0,
                           "rounds_per_minute": 10.0, "burst_length": 1, "burst_pause_seconds": 0.0, "magazine_capacity": 40, "reload_seconds": 6.0,
                           "damage": 0.0, "penetration": 20.0, "shot_noise_range": 300000.0},
                          {"high_arc": False, "blast_radius": 2500.0, "lethal_radius": 600.0, "blast_damage": 150.0, "fragment_penetration": 4.0,
                           "fire_mission_rounds": 4, "min_range": 20000.0, "required_crew": 1, "call_range": 30000.0})
    return mortar, gun


def create_ammo():
    ammo = get_or_create(DATA_ROOT + "/Ammo", "DA_Ammo_HE", unreal.MilAmmoDefinition)
    ammo.set_editor_property("display_name", unreal.Text("Sprenggranate (Platzhalter)"))
    ammo.set_editor_property("ammo_type", make_tag("MilSim.Ammo.HE"))
    ammo.set_editor_property("damage", 0.0)
    ammo.set_editor_property("penetration", 20.0)
    ammo.set_editor_property("splash_radius", 2500.0)
    save(ammo)
    return ammo


def seat(name, role, station=-1, exposed=False, exit_offset=(0.0, 0.0), seconds=2.0, abilities=None):
    s = unreal.MilVehicleSeatDef()
    s.set_editor_property("display_name", unreal.Text(name))
    s.set_editor_property("role", make_tag(role))
    s.set_editor_property("weapon_station", station)
    s.set_editor_property("exposed", exposed)
    s.set_editor_property("exit_offset", unreal.Vector2D(exit_offset[0], exit_offset[1]))
    s.set_editor_property("mount_seconds", seconds)
    if abilities:
        s.set_editor_property("required_abilities", make_tags(abilities))
    return s


def create_field_gun(gun, ammo):
    path = DATA_ROOT + "/Vehicles/DA_Vehicle_FieldGun"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Vehicles/DA_Vehicle_Jeep", path)
        log("Erzeuge " + path)
    asset = load(path)
    asset.set_editor_property("display_name", unreal.Text("Feldgeschuetz (Platzhalter)"))
    asset.set_editor_property("dimensions", unreal.Vector(450.0, 220.0, 160.0))
    # Kein Fahrersitz: unbeweglich (Zugmittel spaeter); Richtschuetze nur Artillerist, Ladeschuetze
    asset.set_editor_property("seats", [
        seat("Richtschuetze", "MilSim.SeatRole.Gunner", station=0, exposed=True, exit_offset=(-300.0, -200.0), seconds=3.0,
             abilities=["MilSim.Ability.Artillery"]),
        seat("Ladeschuetze", "MilSim.SeatRole.Passenger", exposed=True, exit_offset=(-300.0, 200.0), seconds=3.0)])
    station = unreal.MilWeaponStationDef()
    station.set_editor_property("display_name", unreal.Text("Geschuetz"))
    station.set_editor_property("weapon", gun)
    station.set_editor_property("traverse_degrees_per_second", 20.0)
    station.set_editor_property("mount_height", 120.0)
    entry = unreal.MilAmmoLoad()
    entry.set_editor_property("ammo", ammo)
    entry.set_editor_property("rounds", 40)
    station.set_editor_property("ammo", [entry])
    asset.set_editor_property("weapon_stations", [station])
    save(asset)
    log("Feldgeschuetz (Waffenstation Steilfeuer, Richtschuetze nur Artillerist)")
    return asset


def create_units(mortar):
    crew = load(DATA_ROOT + "/Units/DA_Unit_MortarCrew")
    crew.set_editor_property("secondary_weapon", mortar)
    crew.set_editor_property("secondary_ammo", 24)
    save(crew)
    path = DATA_ROOT + "/Units/DA_Unit_MortarLoader"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Units/DA_Unit_Rifleman", path)
        log("Erzeuge " + path)
    loader = load(path)
    loader.set_editor_property("display_name", unreal.Text("Ladeschuetze (Moerser)"))
    loader.set_editor_property("abilities", make_tags(["MilSim.Ability.Mortar"]))
    loader.set_editor_property("secondary_weapon", None)
    loader.set_editor_property("secondary_ammo", 0)
    save(loader)
    log("Moerserschuetze mit Moerser (24 Schuss), Ladeschuetze")


def unit_slot(unit_asset, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def team(name, display, slots, vehicles=None):
    fireteam = load(DATA_ROOT + "/Organizations/DA_Org_Fireteam")
    asset = get_or_create(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", fireteam.get_editor_property("echelon"))
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("units", slots)
    asset.set_editor_property("children", [])
    vehicle_slots = []
    for vehicle in vehicles or []:
        slot = unreal.MilOrgTemplateVehicleSlot()
        slot.set_editor_property("vehicle", vehicle)
        slot.set_editor_property("count", 1)
        vehicle_slots.append(slot)
    asset.set_editor_property("vehicles", vehicle_slots)
    save(asset)
    log("Template {} ({})".format(name, display))
    return asset


def create_teams(field_gun):
    U = DATA_ROOT + "/Units/"
    leader = load(U + "DA_Unit_Leader")
    team("DA_Org_TeamMortar", "Moersertrupp", [unit_slot(leader, "MilSim.Role.Leader", 1, True),
                                               unit_slot(load(U + "DA_Unit_MortarCrew"), "MilSim.Role.MortarCrew", 1, False),
                                               unit_slot(load(U + "DA_Unit_MortarLoader"), "MilSim.Role.MortarCrew", 1, False)])
    team("DA_Org_TeamArtillery", "Artillerietrupp", [unit_slot(leader, "MilSim.Role.Leader", 1, True),
                                                    unit_slot(load(U + "DA_Unit_Artillery"), "MilSim.Role.Artillery", 2, False)],
         [field_gun])


def main():
    mortar, gun = create_weapons()
    ammo = create_ammo()
    field_gun = create_field_gun(gun, ammo)
    create_units(mortar)
    create_teams(field_gun)
    log("Steilfeuer-Inhalte (E-M8) fertig.")


main()
