"""Legt die Spezialisierungen an (Kapitel Ausruestung und Spezialisierung, E-M7; idempotent, docs/CONCEPT_EQUIPMENT.md §3.6).

Waffen: leichtes MG, Praezisionsgewehr, Pistole (PLATZHALTER-Werte).
Einheiten (Kopien des Schuetzen mit Abweichungen): Infanterist (= DA_Unit_Rifleman), Fuehrer, MG-Schuetze, Panzerabwehrschuetze,
Granatpistolenschuetze, Pionier, Scharfschuetze, Moerserschuetze, Artillerist, Sanitaeter, Funker, Hubschrauberpilot,
Flugzeugpilot (vorbereitet), Panzerfahrer (vorbereitet).
Sitzregel: Pilotensitz des Transporthubschraubers nur mit Faehigkeit MilSim.Ability.HeliPilot; die Luft-Gruppe erhaelt dafuer
einen Trupp mit Hubschrauberpilot (DA_Org_FireteamAir).

Voraussetzung: create_phase1_content.py, create_phase5_content.py, create_equipment_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_specialization_content.py" -unattended -nopause -nosplash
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


def weapon(name, display, weapon_class, ammo_type, values, preferred_roles=None):
    asset = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    asset.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag(ammo_type))
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + weapon_class))
    for key, value in values.items():
        stats.set_editor_property(key, value)
    if preferred_roles:
        stats.set_editor_property("preferred_target_roles", make_tags(preferred_roles))
    asset.set_editor_property("stats", stats)
    save(asset)
    log("Waffe {} ({})".format(name, display))
    return asset


def create_weapons():
    lmg = weapon("DA_Weapon_LMG", "Leichtes MG (Platzhalter)", "MachineGun", "MilSim.Ammo.Rifle",
                 {"effective_range": 40000.0, "max_range": 80000.0, "dispersion_degrees": 0.9, "rounds_per_minute": 800.0,
                  "burst_length": 6, "burst_pause_seconds": 0.8, "damage": 35.0, "magazine_capacity": 100, "reload_seconds": 6.0,
                  "projectile_threshold_distance": 20000.0, "muzzle_velocity": 85000.0, "shot_noise_range": 60000.0,
                  "suppression_factor": 2.0})
    sniper = weapon("DA_Weapon_PrecisionRifle", "Praezisionsgewehr (Platzhalter)", "Sniper", "MilSim.Ammo.Rifle",
                    {"effective_range": 80000.0, "max_range": 100000.0, "dispersion_degrees": 0.05, "rounds_per_minute": 40.0,
                     "burst_length": 1, "burst_pause_seconds": 2.5, "damage": 90.0, "magazine_capacity": 5, "reload_seconds": 4.0,
                     "projectile_threshold_distance": 30000.0, "muzzle_velocity": 85000.0, "shot_noise_range": 60000.0,
                     "penetration": 8.0, "preferred_target_factor": 0.3},
                    ["MilSim.Role.Leader", "MilSim.Role.MachineGunner"])
    pistol = weapon("DA_Weapon_Pistol", "Pistole (Platzhalter)", "Rifle", "MilSim.Ammo.Rifle",
                    {"effective_range": 3000.0, "max_range": 5000.0, "dispersion_degrees": 1.5, "rounds_per_minute": 300.0,
                     "burst_length": 1, "burst_pause_seconds": 0.5, "damage": 25.0, "magazine_capacity": 12, "reload_seconds": 2.0,
                     "projectile_threshold_distance": 20000.0, "muzzle_velocity": 35000.0, "shot_noise_range": 20000.0})
    return lmg, sniper, pistol


def unit(name, display, changes):
    path = DATA_ROOT + "/Units/" + name
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Units/DA_Unit_Rifleman", path)
        log("Erzeuge " + path)
    asset = load(path)
    asset.set_editor_property("display_name", unreal.Text(display))
    stats = asset.get_editor_property("stats")
    for key, value in changes.get("stats", {}).items():
        stats.set_editor_property(key, value)
    if "weight" in changes:
        protection = stats.get_editor_property("protection")
        protection.set_editor_property("weight_kg", changes["weight"])
        stats.set_editor_property("protection", protection)
    if "perception" in changes:
        perception = stats.get_editor_property("perception")
        for key, value in changes["perception"].items():
            perception.set_editor_property(key, value)
        stats.set_editor_property("perception", perception)
    asset.set_editor_property("stats", stats)
    asset.set_editor_property("abilities", make_tags(changes.get("abilities", [])))
    if "primary" in changes:
        asset.set_editor_property("primary_weapon", changes["primary"])
    if "magazines" in changes:
        asset.set_editor_property("magazine_count", changes["magazines"])
    secondary, ammo = changes.get("secondary", (None, 0))
    asset.set_editor_property("secondary_weapon", secondary)
    asset.set_editor_property("secondary_ammo", ammo)
    save(asset)
    log("Spezialisierung {} ({})".format(name, display))
    return asset


def create_units(lmg, sniper, pistol):
    W = DATA_ROOT + "/Weapons/"
    rifleman = load(DATA_ROOT + "/Units/DA_Unit_Rifleman")
    rifleman.set_editor_property("display_name", unreal.Text("Infanterist"))
    save(rifleman)
    units = {}
    units["Leader"] = unit("DA_Unit_Leader", "Gruppen-/Truppfuehrer", {"secondary": (load(W + "DA_Weapon_SignalPistol"), 4)})
    units["MachineGunner"] = unit("DA_Unit_MachineGunner", "MG-Schuetze", {"primary": lmg, "magazines": 4, "weight": 16.0})
    units["AntiTank"] = unit("DA_Unit_AntiTank", "Panzerabwehrschuetze", {"secondary": (load(W + "DA_Weapon_Panzerfaust"), 2), "weight": 12.0})
    units["Grenadier"] = unit("DA_Unit_Grenadier", "Granatpistolenschuetze", {"secondary": (load(W + "DA_Weapon_GrenadePistol"), 12)})
    units["Pioneer"] = unit("DA_Unit_Pioneer", "Pionier", {"secondary": (load(W + "DA_Weapon_DemolitionCharge"), 2),
                                                          "abilities": ["MilSim.Ability.Demolition"]})
    units["Sniper"] = unit("DA_Unit_Sniper", "Scharfschuetze", {"primary": sniper, "magazines": 6,
                                                               "perception": {"sight_range": 80000.0, "concealment_factor": 0.5}})
    units["MortarCrew"] = unit("DA_Unit_MortarCrew", "Moerserschuetze", {"abilities": ["MilSim.Ability.Mortar"]})
    units["Artillery"] = unit("DA_Unit_Artillery", "Artillerist", {"abilities": ["MilSim.Ability.Artillery"]})
    units["Medic"] = unit("DA_Unit_Medic", "Sanitaeter", {"abilities": ["MilSim.Ability.Medic"]})
    units["Radio"] = unit("DA_Unit_Radio", "Funker", {"abilities": ["MilSim.Ability.Radio"]})
    units["HeliPilot"] = unit("DA_Unit_HeliPilot", "Hubschrauberpilot", {"abilities": ["MilSim.Ability.HeliPilot"], "magazines": 3})
    units["AircraftPilot"] = unit("DA_Unit_AircraftPilot", "Flugzeugpilot", {"primary": pistol, "magazines": 3,
                                                                            "abilities": ["MilSim.Ability.AircraftPilot"]})
    units["TankDriver"] = unit("DA_Unit_TankDriver", "Panzerfahrer", {"abilities": ["MilSim.Ability.TankDriver"]})
    return units


def configure_heli_seat_rule():
    heli = load(DATA_ROOT + "/Vehicles/DA_Vehicle_TransportHeli")
    seats = heli.get_editor_property("seats")
    driver = make_tag("MilSim.SeatRole.Driver")
    new_seats = []
    for seat in seats:
        # Elemente sind Kopien: geaendert in eine neue Liste uebernehmen
        if unreal.GameplayTagLibrary.matches_tag(seat.get_editor_property("role"), driver, True):
            seat.set_editor_property("required_abilities", make_tags(["MilSim.Ability.HeliPilot"]))
        new_seats.append(seat)
    heli.set_editor_property("seats", new_seats)
    save(heli)
    log("Sitzregel: Pilotensitz des Transporthubschraubers nur fuer Hubschrauberpiloten")


def unit_slot(unit_asset, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def configure_air_squad(pilot):
    # Luft-Gruppe: Fuehrer + Trupp + Trupp mit Hubschrauberpilot (je 4) = 9 Soldaten wie bisher
    rifleman = load(DATA_ROOT + "/Units/DA_Unit_Rifleman")
    fireteam = load(DATA_ROOT + "/Organizations/DA_Org_Fireteam")
    air_team = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_FireteamAir", unreal.MilOrgTemplate)
    air_team.set_editor_property("echelon", fireteam.get_editor_property("echelon"))
    air_team.set_editor_property("display_name", unreal.Text("Trupp (Luft)"))
    air_team.set_editor_property("units", [unit_slot(rifleman, "MilSim.Role.Leader", 1, True),
                                           unit_slot(pilot, "MilSim.Role.HeliPilot", 1, False),
                                           unit_slot(rifleman, "MilSim.Role.Rifleman", 2, False)])
    air_team.set_editor_property("children", [])
    save(air_team)
    squad_air = load(DATA_ROOT + "/Organizations/DA_Org_SquadAir")
    children = []
    for template in [fireteam, air_team]:
        entry = unreal.MilOrgTemplateChild()
        entry.set_editor_property("template", template)
        entry.set_editor_property("count", 1)
        children.append(entry)
    squad_air.set_editor_property("children", children)
    save(squad_air)
    log("Luft-Gruppe mit Hubschrauberpilot (DA_Org_FireteamAir)")


def main():
    lmg, sniper, pistol = create_weapons()
    units = create_units(lmg, sniper, pistol)
    configure_heli_seat_rule()
    configure_air_squad(units["HeliPilot"])
    log("Spezialisierungen (E-M7) fertig.")


main()
