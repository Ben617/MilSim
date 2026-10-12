"""Legt die Inhalte des Kapitels Ausruestung und Spezialisierung an (idempotent, docs/CONCEPT_EQUIPMENT.md).

E-M2: Koerperschutz des Schuetzen (Helm 3, Weste 4, 6 kg; Gewehr-Durchschlag 5, Splitter 2) - PLATZHALTER-Werte
E-M5: Waffenkategorien (Gewehr, Fahrzeug-MG), Fahrzeuge ungeschuetzt: Schadensfaktoren je Waffenkategorie (Benutzer):
      Gewehr 0,25, MG 1, Splitter 1, Panzerabwehr 4, Artillerie 4 (dazu Granatpistole 1, Moerser 4, Sprengladung 4)

Voraussetzung: create_phase1_content.py, create_phase5_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_equipment_content.py" -unattended -nopause -nosplash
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


def set_weapon_class(path, weapon_class):
    weapon = load(path)
    stats = weapon.get_editor_property("stats")
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + weapon_class))
    weapon.set_editor_property("stats", stats)
    save(weapon)
    log("Waffenkategorie {}: {}".format(weapon.get_name(), weapon_class))


def protect_unit(path, helmet, vest, weight):
    unit = load(path)
    stats = unit.get_editor_property("stats")
    protection = unreal.MilUnitProtection()
    protection.set_editor_property("helmet", helmet)
    protection.set_editor_property("vest", vest)
    protection.set_editor_property("weight_kg", weight)
    stats.set_editor_property("protection", protection)
    unit.set_editor_property("stats", stats)
    save(unit)
    log("Koerperschutz {}: Helm {}, Weste {}, {} kg".format(unit.get_name(), helmet, vest, weight))


UNPROTECTED = {"Rifle": 0.25, "MachineGun": 1.0, "Sniper": 0.5, "Grenade": 1.0, "GrenadeLauncher": 1.0,
               "AntiTank": 4.0, "Artillery": 4.0, "Mortar": 4.0, "Explosive": 4.0}


def configure_vehicle(path):
    vehicle = load(path)
    vehicle.set_editor_property("protection_class", make_tag("MilSim.VehicleProtection.None"))
    factors = {}
    for weapon_class, factor in UNPROTECTED.items():
        factors[make_tag("MilSim.WeaponClass." + weapon_class)] = factor
    vehicle.set_editor_property("weapon_class_damage_factors", factors)
    vehicle.set_editor_property("armor_requires_penetration", False)
    save(vehicle)
    log("Fahrzeug {}: ungeschuetzt, Schadensfaktoren je Waffenkategorie".format(vehicle.get_name()))


def main():
    protect_unit(DATA_ROOT + "/Units/DA_Unit_Rifleman", 3.0, 4.0, 6.0)
    set_weapon_class(DATA_ROOT + "/Weapons/DA_Weapon_Rifle", "Rifle")
    set_weapon_class(DATA_ROOT + "/Weapons/DA_Weapon_VehicleMG", "MachineGun")
    for name in ["DA_Vehicle_Jeep", "DA_Vehicle_PatrolBoat", "DA_Vehicle_TransportHeli"]:
        configure_vehicle(DATA_ROOT + "/Vehicles/" + name)
    log("Ausruestungs-Inhalte (E-M2/E-M5) fertig.")


main()
