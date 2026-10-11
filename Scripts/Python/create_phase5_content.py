"""Legt die Phase-5-Inhalte von MilSim an (idempotent).

- Munition 7,62 mm Vollmantel (Leuchtspur), Fahrzeug-MG (PLATZHALTER-Werte)
- Fahrzeug Jeep/Humvee (PLATZHALTER): Fahrer, Beifahrer/Kommandant, MG-Schuetze im Dachring (exponiert), 2 Mitfahrer;
  ungepanzert, Schadensbereiche, Kraftstoff, Laerm, Sichtweite 1 000 m, Untergrundfaktoren, Laderaum-Platzhalter
- Organisations-Template "Gruppe (mot.)": Gruppe (9 Soldaten) mit 2 Jeeps
- Sandbox: blaue motorisierte Gruppe (nicht in automatisierten Tests)

Voraussetzung: create_phase1_content.py (Einheiten, Gruppen-Template, Sandbox).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase5_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
SANDBOX_MAP_PATH = "/Game/MilSim/Maps/L_Phase2_Sandbox"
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


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt (zuerst create_phase1_content.py ausfuehren): " + path)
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


def create_ammo():
    ammo = get_or_create(DATA_ROOT + "/Ammo", "DA_Ammo_762_Ball", unreal.MilAmmoDefinition)
    ammo.set_editor_property("display_name", unreal.Text("7,62 mm VM-Leuchtspur"))
    ammo.set_editor_property("ammo_type", make_tag("MilSim.Ammo.Ball"))
    ammo.set_editor_property("damage", 40.0)
    ammo.set_editor_property("penetration", 8.0)
    ammo.set_editor_property("splash_radius", 0.0)
    ammo.set_editor_property("tracer", True)
    save(ammo)
    return ammo


def create_mg():
    # PLATZHALTER-Werte, keine reale Waffe nachgebildet
    mg = get_or_create(DATA_ROOT + "/Weapons", "DA_Weapon_VehicleMG", unreal.MilWeaponDefinition)
    mg.set_editor_property("display_name", unreal.Text("Fahrzeug-MG (Platzhalter)"))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag("MilSim.Ammo.Ball"))
    stats.set_editor_property("effective_range", 60000.0)
    stats.set_editor_property("max_range", 100000.0)
    stats.set_editor_property("dispersion_degrees", 0.6)
    stats.set_editor_property("rounds_per_minute", 750.0)
    stats.set_editor_property("burst_length", 8)
    stats.set_editor_property("burst_pause_seconds", 0.8)
    stats.set_editor_property("damage", 40.0)
    stats.set_editor_property("magazine_capacity", 100)
    stats.set_editor_property("reload_seconds", 6.0)
    stats.set_editor_property("projectile_threshold_distance", 20000.0)
    stats.set_editor_property("muzzle_velocity", 85000.0)
    stats.set_editor_property("shot_noise_range", 70000.0)
    mg.set_editor_property("stats", stats)
    save(mg)
    return mg


def seat(name, role, station=-1, exposed=False, exit_offset=(0.0, 0.0), seconds=2.0):
    s = unreal.MilVehicleSeatDef()
    s.set_editor_property("display_name", unreal.Text(name))
    s.set_editor_property("role", make_tag(role))
    s.set_editor_property("weapon_station", station)
    s.set_editor_property("exposed", exposed)
    s.set_editor_property("exit_offset", unreal.Vector2D(exit_offset[0], exit_offset[1]))
    s.set_editor_property("mount_seconds", seconds)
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


def create_jeep(mg, ammo):
    jeep = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Jeep", unreal.MilVehicleDefinition)
    jeep.set_editor_property("display_name", unreal.Text("Jeep/Humvee (Platzhalter)"))
    jeep.set_editor_property("category", unreal.MilVehicleCategory.LAND)
    jeep.set_editor_property("dimensions", unreal.Vector(490.0, 220.0, 190.0))

    movement = unreal.MilVehicleMovementParams()
    movement.set_editor_property("max_speed", 2500.0)        # 90 km/h
    movement.set_editor_property("max_reverse_speed", 500.0)
    movement.set_editor_property("cruise_speed", 1100.0)     # ~40 km/h
    movement.set_editor_property("acceleration", 300.0)
    movement.set_editor_property("deceleration", 700.0)
    movement.set_editor_property("turn_radius", 750.0)
    movement.set_editor_property("max_slope_degrees", 30.0)
    jeep.set_editor_property("movement", movement)

    jeep.set_editor_property("surfaces", [
        surface("MilSim.Surface.Road", 1.0, 1.0, 1.0),
        surface("MilSim.Surface.Terrain", 0.6, 1.4, 1.1),
        surface("MilSim.Surface.Forest", 0.3, 1.8, 1.2),
        surface("MilSim.Surface.Mud", 0.25, 2.2, 1.3),
    ])

    fuel = unreal.MilVehicleFuelParams()
    fuel.set_editor_property("capacity", 95.0)
    fuel.set_editor_property("consumption_per_km", 0.18)
    fuel.set_editor_property("idle_per_hour", 2.0)
    jeep.set_editor_property("fuel", fuel)

    noise = unreal.MilVehicleNoiseParams()
    noise.set_editor_property("stationary", 30000.0)
    noise.set_editor_property("moving", 70000.0)
    jeep.set_editor_property("noise", noise)

    perception = unreal.MilPerceptionParams()
    perception.set_editor_property("sight_range", 100000.0)
    perception.set_editor_property("moving_signature_factor", 1.3)
    perception.set_editor_property("firing_signature_factor", 1.5)
    jeep.set_editor_property("perception", perception)

    jeep.set_editor_property("seats", [
        seat("Fahrer", "MilSim.SeatRole.Driver", exit_offset=(50.0, -230.0)),
        seat("Beifahrer/Kommandant", "MilSim.SeatRole.Commander", exit_offset=(50.0, 230.0)),
        seat("MG-Schuetze (Dachring)", "MilSim.SeatRole.Gunner", station=0, exposed=True, exit_offset=(-80.0, -230.0), seconds=3.0),
        seat("Mitfahrer links", "MilSim.SeatRole.Passenger", exit_offset=(-120.0, -230.0)),
        seat("Mitfahrer rechts", "MilSim.SeatRole.Passenger", exit_offset=(-120.0, 230.0)),
    ])
    jeep.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 150.0, 3.0),
        zone("MilSim.VehicleZone.Weapons", 80.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 300.0, 4.0),
        zone("MilSim.VehicleZone.Crew", 100.0, 2.0),
        zone("MilSim.VehicleZone.Fuel", 60.0, 1.0),
    ])
    armor = unreal.MilVehicleArmor()  # ungepanzert
    jeep.set_editor_property("armor", armor)

    station = unreal.MilWeaponStationDef()
    station.set_editor_property("display_name", unreal.Text("MG im Dachring"))
    station.set_editor_property("weapon", mg)
    station.set_editor_property("traverse_degrees_per_second", 120.0)
    station.set_editor_property("min_yaw", -180.0)
    station.set_editor_property("max_yaw", 180.0)
    station.set_editor_property("mount_height", 230.0)
    load_entry = unreal.MilAmmoLoad()
    load_entry.set_editor_property("ammo", ammo)
    load_entry.set_editor_property("rounds", 800)
    station.set_editor_property("ammo", [load_entry])
    jeep.set_editor_property("weapon_stations", [station])

    cargo = unreal.MilVehicleCargoParams()
    cargo.set_editor_property("capacity_kg", 500.0)
    cargo.set_editor_property("slots", ["Munition", "Verpflegung", "Ausruestung"])
    jeep.set_editor_property("cargo", cargo)
    save(jeep)
    return jeep


def create_squad_mot(jeep):
    squad = load(DATA_ROOT + "/Organizations/DA_Org_Squad")
    asset = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_SquadMot", unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", squad.get_editor_property("echelon"))
    asset.set_editor_property("display_name", unreal.Text("Gruppe (mot.)"))
    asset.set_editor_property("units", squad.get_editor_property("units"))
    asset.set_editor_property("children", squad.get_editor_property("children"))
    slot = unreal.MilOrgTemplateVehicleSlot()
    slot.set_editor_property("vehicle", jeep)
    slot.set_editor_property("count", 2)
    asset.set_editor_property("vehicles", [slot])
    save(asset)
    return asset


def add_to_sandbox(squad_mot):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(SANDBOX_MAP_PATH):
        raise RuntimeError("Sandbox konnte nicht geladen werden")
    label = "Spawner_Blue_SquadMot"
    spawner = None
    for actor in eas.get_all_level_actors():
        if actor.get_actor_label() == label:
            spawner = actor
            break
    if spawner is None:
        spawner = eas.spawn_actor_from_class(unreal.MilScenarioSpawner, unreal.Vector(-9000, -9000, 0), unreal.Rotator(0.0, 0.0, 0.0))
        spawner.set_actor_label(label)
        log("Spawner angelegt: " + label)
    spawner.set_editor_property("template", squad_mot)
    spawner.set_editor_property("faction", make_tag("MilSim.Faction.Blue"))
    spawner.set_editor_property("spawn_in_automation_tests", False)
    # Untergrund (P5-M4): Strasse quer durch die Sandbox, Schlammfeld im Sueden (Konsole MilSim.Debug.ShowSurfaces 1)
    for vlabel, tag, center, extent, priority in [
        ("Surface_Road", "MilSim.Surface.Road", (0.0, -9000.0, 0.0), (14500.0, 500.0, 500.0), 1),
        ("Surface_Mud", "MilSim.Surface.Mud", (4000.0, -12500.0, 0.0), (3000.0, 2000.0, 500.0), 2),
    ]:
        volume = None
        for actor in eas.get_all_level_actors():
            if actor.get_actor_label() == vlabel:
                volume = actor
                break
        if volume is None:
            volume = eas.spawn_actor_from_class(unreal.MilSurfaceVolume, unreal.Vector(*center), unreal.Rotator(0.0, 0.0, 0.0))
            volume.set_actor_label(vlabel)
        volume.set_actor_location(unreal.Vector(*center), False, False)
        volume.set_editor_property("surface", make_tag(tag))
        volume.set_editor_property("priority", priority)
        volume.get_editor_property("box").set_box_extent(unreal.Vector(*extent))
    if not les.save_current_level():
        raise RuntimeError("Sandbox konnte nicht gespeichert werden")
    log("Sandbox: motorisierte Gruppe eingetragen")


def main():
    ammo = create_ammo()
    mg = create_mg()
    jeep = create_jeep(mg, ammo)
    squad_mot = create_squad_mot(jeep)
    add_to_sandbox(squad_mot)
    log("Phase-5-Inhalte fertig.")


main()
