"""Kapitel A Nachtrag (A-M12): Drohnen- und Nahbereichsflugabwehr als Daten.

Inhalte:
- Munition und Waffen: 35-mm-Luftsprenggeschoss (Kleinzielradar), tragbarer Flugabwehr-Flugkoerper, Schrotflinte gegen
  FPV-Drohnen im Nahbereich.
- Drohnenabwehrfahrzeug (DA_Vehicle_CounterUAV) mit Schnellfeuerkanone und Kleinzielradar.
- Einheiten: Flugabwehrschuetze (tragbarer Flugkoerper), Stoergeraetbediener (MilSim.Ability.DroneJammer),
  Drohnenabwehrschuetze (Schrotflinte).
- Gliederungen: Drohnenabwehrtrupp (DA_Org_TeamCounterUAV), Besatzung des Drohnenabwehrfahrzeugs
  (DA_Org_CounterUAVCrew), Drohnenabwehrzug (DA_Org_CounterUAVZg).
- Zielgroesse (A-M12) an allen vorhandenen Luftfahrzeugen: Drohnen klein bis sehr klein, Hubschrauber und
  Erdkampfflugzeuge mittel, Transport- und Grossflugzeuge gross.

Voraussetzung: create_land_content.py (Flugabwehr A-M7), create_air_content.py (Drohnen C-M5).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_counterdrone_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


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


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        log("Aktualisiere " + path)
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# ---------------------------------------------------------------- Munition und Waffen

def ammo(name, display, tag, damage, penetration, splash=0.0, tracer=True):
    a = get_or_create(DATA_ROOT + "/Ammo", name, unreal.MilAmmoDefinition)
    a.set_editor_property("display_name", unreal.Text(display))
    a.set_editor_property("ammo_type", make_tag(tag))
    a.set_editor_property("damage", damage)
    a.set_editor_property("penetration", penetration)
    a.set_editor_property("splash_radius", splash)
    a.set_editor_property("tracer", tracer)
    save(a)
    return a


def weapon(name, display, values):
    w = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    w.set_editor_property("display_name", unreal.Text(display + " (Platzhalter)"))
    stats = unreal.MilWeaponStats()
    for key, value in values.items():
        stats.set_editor_property(key, value)
    w.set_editor_property("stats", stats)
    save(w)
    return w


def create_weapons():
    w = {}
    # Luftsprenggeschoss: zerlegt sich am Ziel, daher grosser Wirkradius und geringer Durchschlag
    w["airburst_ammo"] = ammo("DA_Ammo_AirBurst35", "35 mm Luftsprenggeschoss", "MilSim.Ammo.AirBurst35", 120.0, 20.0, splash=400.0)
    w["buckshot_ammo"] = ammo("DA_Ammo_Buckshot", "Schrot", "MilSim.Ammo.Buckshot", 45.0, 3.0, splash=0.0)
    w["manpads_ammo"] = ammo("DA_Ammo_Manpads", "Tragbarer Flugabwehr-Flugkoerper", "MilSim.Ammo.Manpads", 600.0, 60.0, splash=500.0, tracer=False)
    # Schnellfeuerkanone mit Kleinzielradar: 3 km, trifft auch Kleindrohnen (small_target_capable)
    w["cuav_gun"] = weapon("DA_Weapon_CounterUAVGun", "Schnellfeuerkanone 35 mm (Drohnenabwehr)", {
        "ammo_type": make_tag("MilSim.Ammo.AirBurst35"),
        "weapon_class": make_tag("MilSim.WeaponClass.CounterUAVGun"),
        "effective_range": 300000.0, "max_range": 400000.0, "dispersion_degrees": 0.2,
        "rounds_per_minute": 550.0, "burst_length": 12, "burst_pause_seconds": 1.0,
        "damage": 120.0, "penetration": 20.0, "magazine_capacity": 120, "reload_seconds": 8.0,
        "projectile_threshold_distance": 20000.0, "muzzle_velocity": 110000.0, "shot_noise_range": 180000.0,
        "air_reach": unreal.MilAirReach.HIGH, "small_target_capable": True})
    # Tragbarer Flugabwehr-Flugkoerper: Feuern und Vergessen, alle Hoehen, aber keine Kleinzielfeuerleitung
    w["manpads"] = weapon("DA_Weapon_Manpads", "Tragbarer Flugabwehr-Flugkoerper", {
        "ammo_type": make_tag("MilSim.Ammo.Manpads"),
        "weapon_class": make_tag("MilSim.WeaponClass.Manpads"),
        "effective_range": 400000.0, "max_range": 450000.0, "dispersion_degrees": 0.0,
        "rounds_per_minute": 4.0, "burst_length": 1, "burst_pause_seconds": 0.0,
        "damage": 600.0, "penetration": 60.0, "magazine_capacity": 1, "reload_seconds": 20.0,
        "projectile_threshold_distance": 1000000.0, "muzzle_velocity": 60000.0, "shot_noise_range": 150000.0,
        "air_reach": unreal.MilAirReach.HIGH, "guided": True, "guided_speed": 60000.0, "fire_and_forget": True,
        "min_range": 20000.0,
        # KA-M8 (C3): nur Luftziele - ein Flugabwehr-Flugkoerper hat gegen Infanterie nichts zu suchen
        "air_targets_only": True, "prefer_air_targets": True})
    # Schrotflinte: nur Tiefflug, dafuer gegen Kleinstziele brauchbar
    w["shotgun"] = weapon("DA_Weapon_Shotgun", "Schrotflinte (Drohnenabwehr)", {
        "ammo_type": make_tag("MilSim.Ammo.Buckshot"),
        "weapon_class": make_tag("MilSim.WeaponClass.Shotgun"),
        "effective_range": 7000.0, "max_range": 10000.0, "dispersion_degrees": 1.5,
        "rounds_per_minute": 60.0, "burst_length": 1, "burst_pause_seconds": 1.0,
        "damage": 45.0, "penetration": 3.0, "magazine_capacity": 6, "reload_seconds": 6.0,
        "projectile_threshold_distance": 20000.0, "muzzle_velocity": 40000.0, "shot_noise_range": 40000.0,
        "air_reach": unreal.MilAirReach.NAP_OF_EARTH, "small_target_capable": True,
        # KA-M8 (C3): Luftziele zuerst, Bodenziele bleiben moeglich (die Flinte ist auch Nahkampfwaffe)
        "prefer_air_targets": True})
    return w


# ---------------------------------------------------------------- Drohnenabwehrfahrzeug

def create_vehicle(w):
    V = DATA_ROOT + "/Vehicles"
    path = V + "/DA_Vehicle_CounterUAV"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_AAGun", path)
    v = load(path)
    v.set_editor_property("display_name", unreal.Text("Drohnenabwehrfahrzeug (Platzhalter)"))
    v.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.CounterUAV"))
    v.set_editor_property("capabilities", make_tags(["MilSim.VehicleCapability.Sensor.Radar"]))
    station = unreal.MilWeaponStationDef()
    station.set_editor_property("display_name", unreal.Text("Schnellfeuerkanone mit Kleinzielradar"))
    station.set_editor_property("weapon", w["cuav_gun"])
    station.set_editor_property("traverse_degrees_per_second", 90.0)
    station.set_editor_property("min_yaw", -180.0)
    station.set_editor_property("max_yaw", 180.0)
    station.set_editor_property("mount_height", 280.0)
    load_entry = unreal.MilAmmoLoad()
    load_entry.set_editor_property("ammo", w["airburst_ammo"])
    load_entry.set_editor_property("rounds", 480)
    station.set_editor_property("ammo", [load_entry])
    station.set_editor_property("prefer_air", True)
    station.set_editor_property("needs_radar", True)
    v.set_editor_property("weapon_stations", [station])
    perception = v.get_editor_property("perception")
    perception.set_editor_property("sight_range", 400000.0)	# Kleinzielradar: grosse Grundreichweite, die Zielgroesse kuerzt sie
    v.set_editor_property("perception", perception)
    save(v)
    log("Drohnenabwehrfahrzeug angelegt")
    return v


# ---------------------------------------------------------------- Einheiten und Gliederungen

def unit_from(source, name, display, changes):
    path = DATA_ROOT + "/Units/" + name
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Units/" + source, path)
    u = load(path)
    u.set_editor_property("display_name", unreal.Text(display + " (Platzhalter)"))
    if "primary" in changes:
        u.set_editor_property("primary_weapon", changes["primary"])
    if "magazines" in changes:
        u.set_editor_property("magazine_count", changes["magazines"])
    u.set_editor_property("abilities", make_tags(changes.get("abilities", [])))
    secondary, ammo_count = changes.get("secondary", (None, 0))
    u.set_editor_property("secondary_weapon", secondary)
    u.set_editor_property("secondary_ammo", ammo_count)
    save(u)
    return u


def unit_slot(unit_asset, role, count, commander=False):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def vehicle_slot(vehicle_asset, count):
    slot = unreal.MilOrgTemplateVehicleSlot()
    slot.set_editor_property("vehicle", vehicle_asset)
    slot.set_editor_property("count", count)
    return slot


def child_slot(template_asset, count, role=None):
    slot = unreal.MilOrgTemplateChild()
    slot.set_editor_property("template", template_asset)
    slot.set_editor_property("count", count)
    if role:
        slot.set_editor_property("doctrine_role", make_tag(role))
    return slot


def template(name, display, echelon_from, units, vehicles, children=None, branch="MilSim.Branch.AirDefense", short=None):
    t = get_or_create(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
    t.set_editor_property("echelon", load(DATA_ROOT + "/Organizations/" + echelon_from).get_editor_property("echelon"))
    t.set_editor_property("display_name", unreal.Text(display))
    t.set_editor_property("branch", make_tag(branch))
    if short:
        t.set_editor_property("short_name", short)
    t.set_editor_property("units", units)
    t.set_editor_property("children", list(children or []))
    t.set_editor_property("vehicles", vehicles)
    save(t)
    return t


def create_teams(w, cuav_vehicle):
    gunner = unit_from("DA_Unit_ATGM", "DA_Unit_AirDefenseGunner", "Flugabwehrschuetze",
                       {"primary": w["manpads"], "magazines": 3})
    jammer = unit_from("DA_Unit_Radio", "DA_Unit_DroneJammer", "Stoergeraetbediener",
                       {"abilities": ["MilSim.Ability.DroneJammer", "MilSim.Ability.Radio"]})
    shooter = unit_from("DA_Unit_Rifleman", "DA_Unit_CounterDroneShooter", "Drohnenabwehrschuetze",
                        {"primary": w["shotgun"], "magazines": 8})
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    O = lambda n: load(DATA_ROOT + "/Organizations/" + n)
    team = template("DA_Org_TeamCounterUAV", "Drohnenabwehrtrupp", "DA_Org_Fireteam",
                    [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True),
                     unit_slot(gunner, "MilSim.Role.AirDefense", 2),
                     unit_slot(jammer, "MilSim.Role.Radio", 1),
                     unit_slot(shooter, "MilSim.Role.Rifleman", 1)],
                    [], short="DrohAbwTrp")
    crew = template("DA_Org_CounterUAVCrew", "Drohnenabwehrfahrzeug-Besatzung", "DA_Org_Fireteam",
                    [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True),
                     unit_slot(U("Driver"), "MilSim.Role.Driver", 1),
                     unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 1)],
                    [vehicle_slot(cuav_vehicle, 1)], short="DrohAbwBes")
    template("DA_Org_CounterUAVZg", "Drohnenabwehrzug", "DA_Org_Platoon",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True)], [],
             [child_slot(crew, 2), child_slot(team, 2)], short="DrohAbwZg")
    log("Drohnenabwehrtrupp, Fahrzeugbesatzung und Drohnenabwehrzug angelegt")


# ---------------------------------------------------------------- Zielgroessen der vorhandenen Luftfahrzeuge

SIZES = {
    "DA_Vehicle_SmallUAV": unreal.MilAirTargetSize.MICRO,
    "DA_Vehicle_FPV": unreal.MilAirTargetSize.MICRO,
    "DA_Vehicle_LoiteringMunition": unreal.MilAirTargetSize.SMALL,
    "DA_Vehicle_ReconUAV": unreal.MilAirTargetSize.SMALL,
    "DA_Vehicle_CombatUAV": unreal.MilAirTargetSize.SMALL,
    "DA_Vehicle_AttackHeli": unreal.MilAirTargetSize.MEDIUM,
    "DA_Vehicle_TransportHeli": unreal.MilAirTargetSize.MEDIUM,
    "DA_Vehicle_CAS": unreal.MilAirTargetSize.MEDIUM,
    "DA_Vehicle_Fighter": unreal.MilAirTargetSize.MEDIUM,
    "DA_Vehicle_TacticalBomber": unreal.MilAirTargetSize.MEDIUM,
    "DA_Vehicle_Bomber": unreal.MilAirTargetSize.LARGE,
    "DA_Vehicle_StrategicBomber": unreal.MilAirTargetSize.LARGE,
    "DA_Vehicle_TransportPlane": unreal.MilAirTargetSize.LARGE,
    "DA_Vehicle_AEW": unreal.MilAirTargetSize.LARGE,
    "DA_Vehicle_AirborneCommand": unreal.MilAirTargetSize.LARGE,
    "DA_Vehicle_Tanker": unreal.MilAirTargetSize.LARGE,
}


def set_air_sizes():
    count = 0
    for name, size in SIZES.items():
        path = DATA_ROOT + "/Vehicles/" + name
        if not eal.does_asset_exist(path):
            log("uebersprungen (fehlt): " + name)
            continue
        v = load(path)
        flight = v.get_editor_property("flight")
        flight.set_editor_property("air_size", size)
        v.set_editor_property("flight", flight)
        save(v)
        count += 1
    log("Zielgroesse an {} Luftfahrzeugen gesetzt".format(count))


def main():
    w = create_weapons()
    cuav = create_vehicle(w)
    create_teams(w, cuav)
    set_air_sizes()
    log("Kapitel A Nachtrag: Drohnenabwehr angelegt (A-M12)")


main()
