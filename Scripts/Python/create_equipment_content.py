"""Legt die Inhalte des Kapitels Ausruestung und Spezialisierung an (idempotent, docs/CONCEPT_EQUIPMENT.md).

E-M2: Koerperschutz des Schuetzen (Helm 3, Weste 4, 6 kg; Gewehr-Durchschlag 5, Splitter 2) - PLATZHALTER-Werte
E-M5: Waffenkategorien (Gewehr, Fahrzeug-MG), Fahrzeuge ungeschuetzt: Schadensfaktoren je Waffenkategorie (Benutzer):
      Gewehr 0,25, MG 1, Splitter 1, Panzerabwehr 4, Artillerie 4 (dazu Granatpistole 1, Moerser 4, Sprengladung 4)
E-M6: Zusatzwaffen Panzerfaust, Granatpistole, Signalpistole, Leuchtpistole, Sprengladung (PLATZHALTER-Werte);
      Fahrzeuge: Totalverlust ab 600 Schaden je Treffer (Panzerfaust 200 x 4)

Voraussetzung: create_phase1_content.py, create_phase5_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_equipment_content.py" -unattended -nopause -nosplash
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


def secondary_weapon(name, display, weapon_class, effect, stats_values, secondary_values):
    weapon = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    weapon.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + weapon_class))
    stats.set_editor_property("magazine_capacity", 1)
    stats.set_editor_property("burst_length", 1)
    for key, value in stats_values.items():
        stats.set_editor_property(key, value)
    weapon.set_editor_property("stats", stats)
    secondary = unreal.MilSecondaryWeaponParams()
    secondary.set_editor_property("effect", effect)
    for key, value in secondary_values.items():
        secondary.set_editor_property(key, value)
    weapon.set_editor_property("secondary", secondary)
    save(weapon)
    log("Zusatzwaffe {} ({})".format(name, display))


def create_secondary_weapons():
    E = unreal.MilSecondaryEffect
    # Panzerfaust: Hohlladung, flach, 300 m; Volltreffer 200 (x4 gegen ungeschuetzte Fahrzeuge), Durchschlag 300
    secondary_weapon("DA_Weapon_Panzerfaust", "Panzerfaust", "AntiTank", E.SHAPED_CHARGE,
                     {"effective_range": 20000.0, "max_range": 30000.0, "dispersion_degrees": 0.4, "muzzle_velocity": 15000.0,
                      "damage": 200.0, "penetration": 300.0, "shot_noise_range": 60000.0},
                     {"blast_radius": 300.0, "lethal_radius": 100.0, "blast_damage": 60.0, "ready_seconds": 2.0, "cooldown": 6.0})
    # Granatpistole 40 mm: flach bis 350 m, Splitter wie eine kleine Handgranate
    secondary_weapon("DA_Weapon_GrenadePistol", "Granatpistole", "GrenadeLauncher", E.FRAGMENTATION,
                     {"effective_range": 25000.0, "max_range": 35000.0, "dispersion_degrees": 0.8, "muzzle_velocity": 7600.0,
                      "damage": 0.0, "penetration": 10.0, "shot_noise_range": 30000.0},
                     {"blast_radius": 500.0, "lethal_radius": 150.0, "blast_damage": 70.0, "ready_seconds": 1.5, "cooldown": 3.0})
    # Signalpistole: markiert einen Ort (Feueranforderung E-M8), nur auf Befehl
    secondary_weapon("DA_Weapon_SignalPistol", "Signalpistole", "Signal", E.SIGNAL,
                     {"effective_range": 20000.0, "max_range": 20000.0, "dispersion_degrees": 1.0, "muzzle_velocity": 8000.0,
                      "damage": 0.0, "penetration": 0.0, "shot_noise_range": 20000.0},
                     {"high_arc": True, "effect_seconds": 30.0, "effect_radius": 2000.0, "ready_seconds": 1.0, "cooldown": 2.0, "auto_use": False})
    # Leuchtpistole: Leuchtkugel brennt 25 s in 60 m Hoehe, Gegner im Umkreis von 60 m gelten als gesehen
    secondary_weapon("DA_Weapon_FlarePistol", "Leuchtpistole", "Flare", E.FLARE,
                     {"effective_range": 20000.0, "max_range": 20000.0, "dispersion_degrees": 1.5, "muzzle_velocity": 8000.0,
                      "damage": 0.0, "penetration": 0.0, "shot_noise_range": 20000.0},
                     {"effect_seconds": 25.0, "effect_radius": 6000.0, "flare_height": 6000.0, "ready_seconds": 1.0, "cooldown": 2.0, "auto_use": False})
    # Sprengladung (Pionier): bis 60 m heran, 4 s legen, 8 s Zuender; 1500 gegen das Fahrzeug, Sprengwirkung 10 m
    secondary_weapon("DA_Weapon_DemolitionCharge", "Sprengladung", "Explosive", E.DEMOLITION,
                     {"effective_range": 6000.0, "max_range": 6000.0, "dispersion_degrees": 0.0, "muzzle_velocity": 1000.0,
                      "damage": 1500.0, "penetration": 500.0, "shot_noise_range": 80000.0},
                     {"blast_radius": 1000.0, "lethal_radius": 300.0, "blast_damage": 150.0, "place_seconds": 4.0, "fuse_seconds": 8.0,
                      "cooldown": 2.0, "auto_use": False})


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
    vehicle.set_editor_property("catastrophic_damage", 600.0)
    save(vehicle)
    log("Fahrzeug {}: ungeschuetzt, Schadensfaktoren je Waffenkategorie".format(vehicle.get_name()))


def main():
    protect_unit(DATA_ROOT + "/Units/DA_Unit_Rifleman", 3.0, 4.0, 6.0)
    set_weapon_class(DATA_ROOT + "/Weapons/DA_Weapon_Rifle", "Rifle")
    set_weapon_class(DATA_ROOT + "/Weapons/DA_Weapon_VehicleMG", "MachineGun")
    for name in ["DA_Vehicle_Jeep", "DA_Vehicle_PatrolBoat", "DA_Vehicle_TransportHeli"]:
        configure_vehicle(DATA_ROOT + "/Vehicles/" + name)
    create_secondary_weapons()
    log("Ausruestungs-Inhalte (E-M2/E-M5/E-M6) fertig.")


main()
