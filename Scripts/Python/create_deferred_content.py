"""Legt die Inhalte des Kapitels Zurueckgestellte Punkte an (idempotent).

- Z-M3: Kampfpanzer (PLATZHALTER) als Kettenfahrzeug: Wenden auf der Stelle, schwer gepanzert, Sitzregel Fahrer = Panzerfahrer;
  Template "Panzerbesatzung" (Kommandant, Richtschuetze, Ladeschuetze, Panzerfahrer) mit einem Panzer
- Z-M4: Turm mit Kanone (Spreng- und Panzergranate, Fahrzeuge zuerst, Ladeschuetze) und Koax-MG, Panzerung je Seite
  (Panzerfaust nur von Seite/Heck), Nebelwurfanlage; Template "Panzerzug" (4 Panzer)
- Z-M5: Gueter Panzer- und Schuetzenminen; Transport-Lkw fuehrt Minen mit
- Z-M7: Template "Zug (gepanzert)" fuer den Lastfall Armor (drei motorisierte Gruppen und eine Panzerbesatzung)

Voraussetzung: create_phase5_content.py, create_specialization_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_deferred_content.py" -unattended -nopause -nosplash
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


def zone(tag, health, weight):
    z = unreal.MilVehicleZoneDef()
    z.set_editor_property("zone", make_tag(tag))
    z.set_editor_property("max_health", health)
    z.set_editor_property("hit_weight", weight)
    return z


def surface(tag, speed, fuel, noise):
    f = unreal.MilSurfaceFactors()
    f.set_editor_property("surface", make_tag(tag))
    f.set_editor_property("speed_factor", speed)
    f.set_editor_property("fuel_factor", fuel)
    f.set_editor_property("noise_factor", noise)
    return f


def unit_slot(unit_asset, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def create_tank_weapons():
    he = get_or_create(DATA_ROOT + "/Ammo", "DA_Ammo_120_HE", unreal.MilAmmoDefinition)
    he.set_editor_property("display_name", unreal.Text("Sprenggranate (Platzhalter)"))
    he.set_editor_property("ammo_type", make_tag("MilSim.Ammo.HighExplosive"))
    he.set_editor_property("damage", 250.0)
    he.set_editor_property("penetration", 60.0)
    he.set_editor_property("splash_radius", 800.0)
    he.set_editor_property("tracer", True)
    save(he)
    ap = get_or_create(DATA_ROOT + "/Ammo", "DA_Ammo_120_AP", unreal.MilAmmoDefinition)
    ap.set_editor_property("display_name", unreal.Text("Panzergranate (Platzhalter)"))
    ap.set_editor_property("ammo_type", make_tag("MilSim.Ammo.ArmorPiercing"))
    ap.set_editor_property("damage", 700.0)
    ap.set_editor_property("penetration", 650.0)
    ap.set_editor_property("splash_radius", 0.0)
    ap.set_editor_property("tracer", True)
    save(ap)
    cannon = get_or_create(DATA_ROOT + "/Weapons", "DA_Weapon_TankCannon", unreal.MilWeaponDefinition)
    cannon.set_editor_property("display_name", unreal.Text("Panzerkanone (Platzhalter)"))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag("MilSim.Ammo.ArmorPiercing"))
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass.Cannon"))
    stats.set_editor_property("effective_range", 200000.0)
    stats.set_editor_property("max_range", 300000.0)
    stats.set_editor_property("dispersion_degrees", 0.06)
    stats.set_editor_property("rounds_per_minute", 60.0)
    stats.set_editor_property("burst_length", 1)
    stats.set_editor_property("burst_pause_seconds", 0.0)
    stats.set_editor_property("damage", 700.0)
    stats.set_editor_property("penetration", 650.0)
    stats.set_editor_property("magazine_capacity", 1)
    stats.set_editor_property("reload_seconds", 6.0)       # mit Ladeschuetze; ohne doppelt so lang
    stats.set_editor_property("projectile_threshold_distance", 20000.0)
    stats.set_editor_property("muzzle_velocity", 160000.0)
    stats.set_editor_property("shot_noise_range", 200000.0)
    cannon.set_editor_property("stats", stats)
    save(cannon)
    return cannon, he, ap


def station(name, weapon, loads, height, traverse, prefer_vehicles=False, gunner_from=-1, needs_loader=False):
    st = unreal.MilWeaponStationDef()
    st.set_editor_property("display_name", unreal.Text(name))
    st.set_editor_property("weapon", weapon)
    st.set_editor_property("traverse_degrees_per_second", traverse)
    st.set_editor_property("min_yaw", -180.0)
    st.set_editor_property("max_yaw", 180.0)
    st.set_editor_property("mount_height", height)
    entries = []
    for ammo, rounds in loads:
        entry = unreal.MilAmmoLoad()
        entry.set_editor_property("ammo", ammo)
        entry.set_editor_property("rounds", rounds)
        entries.append(entry)
    st.set_editor_property("ammo", entries)
    st.set_editor_property("prefer_vehicles", prefer_vehicles)
    st.set_editor_property("gunner_from_station", gunner_from)
    st.set_editor_property("needs_loader", needs_loader)
    return st


def create_tank(cannon, he, ap):
    tank = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Tank", unreal.MilVehicleDefinition)
    tank.set_editor_property("display_name", unreal.Text("Kampfpanzer (Platzhalter)"))
    tank.set_editor_property("category", unreal.MilVehicleCategory.LAND)
    tank.set_editor_property("dimensions", unreal.Vector(950.0, 370.0, 240.0))

    movement = unreal.MilVehicleMovementParams()
    movement.set_editor_property("max_speed", 1800.0)        # 65 km/h
    movement.set_editor_property("max_reverse_speed", 600.0)
    movement.set_editor_property("cruise_speed", 900.0)      # ~32 km/h
    movement.set_editor_property("acceleration", 220.0)
    movement.set_editor_property("deceleration", 600.0)
    movement.set_editor_property("turn_radius", 900.0)
    movement.set_editor_property("max_slope_degrees", 35.0)
    movement.set_editor_property("tracked", True)
    movement.set_editor_property("pivot_yaw_rate_degrees", 35.0)
    movement.set_editor_property("pivot_heading_degrees", 45.0)
    tank.set_editor_property("movement", movement)

    # Kette: langsamer auf der Strasse als Radfahrzeuge (MaxSpeed), dafuer gut im Gelaende
    tank.set_editor_property("surfaces", [
        surface("MilSim.Surface.Road", 1.0, 1.0, 1.0),
        surface("MilSim.Surface.Terrain", 0.85, 1.3, 1.1),
        surface("MilSim.Surface.Forest", 0.5, 1.6, 1.2),
        surface("MilSim.Surface.Mud", 0.6, 1.8, 1.2),
    ])

    fuel = unreal.MilVehicleFuelParams()
    fuel.set_editor_property("capacity", 1200.0)
    fuel.set_editor_property("consumption_per_km", 4.0)
    fuel.set_editor_property("idle_per_hour", 30.0)
    tank.set_editor_property("fuel", fuel)

    noise = unreal.MilVehicleNoiseParams()
    noise.set_editor_property("stationary", 40000.0)
    noise.set_editor_property("moving", 120000.0)
    tank.set_editor_property("noise", noise)

    perception = unreal.MilPerceptionParams()
    perception.set_editor_property("sight_range", 150000.0)
    perception.set_editor_property("moving_signature_factor", 1.4)
    perception.set_editor_property("firing_signature_factor", 1.6)
    tank.set_editor_property("perception", perception)

    tank.set_editor_property("seats", [
        seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, 280.0), seconds=4.0),
        seat("Richtschuetze", "MilSim.SeatRole.Gunner", station=0, exit_offset=(0.0, -280.0), seconds=4.0),
        seat("Ladeschuetze", "MilSim.SeatRole.Loader", exit_offset=(-100.0, 280.0), seconds=4.0),
        seat("Fahrer", "MilSim.SeatRole.Driver", exit_offset=(300.0, -280.0), seconds=4.0, abilities=["MilSim.Ability.TankDriver"]),
    ])
    tank.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 400.0, 3.0),
        zone("MilSim.VehicleZone.Weapons", 300.0, 2.0),
        zone("MilSim.VehicleZone.Hull", 1200.0, 4.0),
        zone("MilSim.VehicleZone.Crew", 400.0, 1.5),
        zone("MilSim.VehicleZone.Fuel", 300.0, 1.0),
    ])
    armor = unreal.MilVehicleArmor()
    # Panzerfaust (Durchschlag 300) wirkt nur von Seite, Heck und oben; Panzergranate (650) auch frontal
    armor.set_editor_property("front", 500.0)
    armor.set_editor_property("side", 250.0)
    armor.set_editor_property("rear", 150.0)
    armor.set_editor_property("top", 100.0)
    tank.set_editor_property("armor", armor)
    tank.set_editor_property("protection_class", make_tag("MilSim.VehicleProtection.Heavy"))
    tank.set_editor_property("armor_requires_penetration", True)
    tank.set_editor_property("catastrophic_damage", 1500.0)
    tank.set_editor_property("weapon_class_damage_factors", {make_tag("MilSim.WeaponClass.AntiTank"): 2.0,
                                                              make_tag("MilSim.WeaponClass.Explosive"): 2.0})
    tank.set_editor_property("smoke_launcher_salvos", 2)
    mg = load(DATA_ROOT + "/Weapons/DA_Weapon_VehicleMG")
    ball = load(DATA_ROOT + "/Ammo/DA_Ammo_762_Ball")
    tank.set_editor_property("weapon_stations", [
        station("Kanone (Turm)", cannon, [(he, 16), (ap, 24)], 230.0, 40.0, prefer_vehicles=True, needs_loader=True),
        station("Koax-MG", mg, [(ball, 2000)], 230.0, 40.0, gunner_from=0),
    ])
    save(tank)
    return tank


def create_tank_crew(tank):
    leader = load(DATA_ROOT + "/Units/DA_Unit_Leader")
    rifleman = load(DATA_ROOT + "/Units/DA_Unit_Rifleman")
    driver = load(DATA_ROOT + "/Units/DA_Unit_TankDriver")
    fireteam = load(DATA_ROOT + "/Organizations/DA_Org_Fireteam")
    crew = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_TankCrew", unreal.MilOrgTemplate)
    crew.set_editor_property("echelon", fireteam.get_editor_property("echelon"))
    crew.set_editor_property("display_name", unreal.Text("Panzerbesatzung"))
    crew.set_editor_property("units", [unit_slot(leader, "MilSim.Role.Leader", 1, True),
                                       unit_slot(rifleman, "MilSim.Role.Rifleman", 2, False),
                                       unit_slot(driver, "MilSim.Role.TankDriver", 1, False)])
    crew.set_editor_property("children", [])
    slot = unreal.MilOrgTemplateVehicleSlot()
    slot.set_editor_property("vehicle", tank)
    slot.set_editor_property("count", 1)
    crew.set_editor_property("vehicles", [slot])
    save(crew)
    return crew


def create_tank_platoon(crew):
    platoon = load(DATA_ROOT + "/Organizations/DA_Org_Platoon")
    asset = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_TankPlatoon", unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", platoon.get_editor_property("echelon"))
    asset.set_editor_property("display_name", unreal.Text("Panzerzug"))
    asset.set_editor_property("units", [])
    entry = unreal.MilOrgTemplateChild()
    entry.set_editor_property("template", crew)
    entry.set_editor_property("count", 4)
    asset.set_editor_property("children", [entry])
    asset.set_editor_property("vehicles", [])
    save(asset)
    return asset


def create_mine_supplies():
    folder = DATA_ROOT + "/Supply"
    for asset_name, tag, name, kg, m3 in [("DA_Supply_MinesAT", "MilSim.Supply.Mines.AntiTank", "Panzerminen", 10.0, 0.012),
                                          ("DA_Supply_MinesAP", "MilSim.Supply.Mines.AntiPersonnel", "Schuetzenminen", 0.5, 0.001)]:
        asset = get_or_create(folder, asset_name, unreal.MilSupplyDefinition)
        asset.set_editor_property("supply", make_tag(tag))
        asset.set_editor_property("display_name", name)
        asset.set_editor_property("unit_name", "Stueck")
        asset.set_editor_property("weight_kg", kg)
        asset.set_editor_property("volume_m3", m3)
        save(asset)
    truck = load(DATA_ROOT + "/Vehicles/DA_Vehicle_SupplyTruck")
    cargo = truck.get_editor_property("cargo")
    allowed = cargo.get_editor_property("allowed_supplies")
    for tag in ["MilSim.Supply.Mines.AntiTank", "MilSim.Supply.Mines.AntiPersonnel"]:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(allowed, make_tag(tag))
        if result is not None:
            allowed = result
    cargo.set_editor_property("allowed_supplies", allowed)
    items = [i for i in cargo.get_editor_property("initial_cargo")
             if not str(unreal.GameplayTagLibrary.get_tag_name(i.get_editor_property("supply"))).startswith("MilSim.Supply.Mines")]
    for tag, amount in [("MilSim.Supply.Mines.AntiTank", 24), ("MilSim.Supply.Mines.AntiPersonnel", 48)]:
        entry = unreal.MilInventoryItem()
        entry.set_editor_property("supply", make_tag(tag))
        entry.set_editor_property("amount", float(amount))
        items.append(entry)
    cargo.set_editor_property("initial_cargo", items)
    truck.set_editor_property("cargo", cargo)
    save(truck)


def create_armor_platoon(crew):
    mot = load(DATA_ROOT + "/Organizations/DA_Org_PlatoonMot")
    asset = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_PlatoonArmor", unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", mot.get_editor_property("echelon"))
    asset.set_editor_property("display_name", unreal.Text("Zug (gepanzert)"))
    asset.set_editor_property("units", mot.get_editor_property("units"))
    children = list(mot.get_editor_property("children"))
    entry = unreal.MilOrgTemplateChild()
    entry.set_editor_property("template", crew)
    entry.set_editor_property("count", 1)
    children.append(entry)
    asset.set_editor_property("children", children)
    asset.set_editor_property("vehicles", [])
    save(asset)
    return asset


def main():
    cannon, he, ap = create_tank_weapons()
    tank = create_tank(cannon, he, ap)
    crew = create_tank_crew(tank)
    create_tank_platoon(crew)
    create_mine_supplies()
    create_armor_platoon(crew)
    log("Kapitel Z: Inhalte angelegt.")


main()
