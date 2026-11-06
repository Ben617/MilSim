"""Uebungskarte Landstreitkraefte (Kapitel A, A-M11): L_Land_Test.

PLATZHALTER-Geometrie, 2 km x 1,5 km, Navmesh ueber die ganze Flaeche. Fluss (Nord-Sued) bei x = 0 ohne Bruecke im Norden (Brueckenlegepanzer),
feste Strassenbruecke im Sueden (sprengbar), Schneefeld im Nordwesten, Panzerminenfeld und Panzersperren vor dem Fluss, Verbandsplatz (Depot).
Szenario: Verwundung an (A-M10), Befehlsverzug aus.

Blau (Westen, Spieler): Panzergrenadierzug, Spaehtrupp, Raketenjagdpanzer, Panzerhaubitze, Panzermoerser, Raketenwerfer, Radar (Anhaenger)
und Artillerieortung, Flugabwehr (Kanonenpanzer, Feuerleitung, Starter), ELOKA, Fernmelde, Gefechtsstand (Kommando-Lkw), Brueckenlegepanzer,
Pionier- und Minenraeumpanzer, Bergepanzer, Sanitaetstrupp, leichte Fahrzeuge (Humvee, Krad, Quad, Spezialkraefte, Ueberschnee).
Rot (KI, Osten): Panzerzug, Gruppe (Transportpanzer), Moerser, Hubschraubergruppe, ELOKA-Trupp.

Voraussetzung: create_land_content.py (und dessen Voraussetzungen), create_structures_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_land_map.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_Land_Test"
eal = unreal.EditorAssetLibrary

SIZE_X, SIZE_Y = 200000.0, 150000.0  # cm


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


def spawn(eas, cls, label, location, yaw=0.0):
    actor = eas.spawn_actor_from_class(cls, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if actor is None:
        raise RuntimeError("Actor konnte nicht erzeugt werden: " + label)
    actor.set_actor_label(label)
    return actor


def spawner(eas, label, template_name, faction, location, yaw, spacing=250.0, mount=False):
    actor = spawn(eas, unreal.MilScenarioSpawner, label, unreal.Vector(location[0], location[1], 0.0), yaw)
    actor.set_editor_property("template", load(DATA_ROOT + "/Organizations/" + template_name))
    actor.set_editor_property("faction", make_tag("MilSim.Faction." + faction))
    actor.set_editor_property("unit_spacing", spacing)
    actor.set_editor_property("spawn_in_automation_tests", True)  # Rauchtest MilSim.Game.Integration.LandMap
    actor.set_editor_property("mount_on_spawn", mount)
    return actor


def structure(eas, label, asset, faction, location, yaw):
    definition = load(DATA_ROOT + "/Structures/" + asset)
    height = definition.get_editor_property("height")
    actor = spawn(eas, unreal.MilStructureActor, label, unreal.Vector(location[0], location[1], max(height, 10.0) * 0.5), yaw)
    actor.set_editor_property("definition", definition)
    actor.set_editor_property("faction", make_tag("MilSim.Faction." + faction) if faction else unreal.GameplayTag())
    return actor


def surface(eas, label, tag, center, extent, priority):
    volume = spawn(eas, unreal.MilSurfaceVolume, label, unreal.Vector(center[0], center[1], 0.0))
    volume.set_editor_property("surface", make_tag(tag))
    volume.set_editor_property("priority", priority)
    volume.get_editor_property("box").set_box_extent(unreal.Vector(*extent))
    return volume


def create_map():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        log("Karte existiert bereits, wird neu angelegt: " + MAP_PATH)
        eal.delete_asset(MAP_PATH)
    if not les.new_level(MAP_PATH):
        raise RuntimeError("Karte konnte nicht angelegt werden: " + MAP_PATH)

    floor = spawn(eas, unreal.StaticMeshActor, "Floor_Placeholder", unreal.Vector(0, 0, 0))
    floor.static_mesh_component.set_static_mesh(load("/Engine/BasicShapes/Plane"))
    floor.static_mesh_component.set_material(0, load("/Engine/EngineMaterials/WorldGridMaterial"))
    floor.set_actor_scale3d(unreal.Vector(SIZE_X / 100.0, SIZE_Y / 100.0, 1.0))
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    spawn(eas, unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(eas, unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 500))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-60000, 0, 20000))

    scenario = spawn(eas, unreal.MilScenarioSettingsActor, "ScenarioSettings", unreal.Vector(0, 0, 200))
    scenario.set_editor_property("wounding", True)

    # Gelaende: Fluss mit fester Bruecke im Sueden, Schneefeld, Minenfeld und Sperren vor dem Fluss, Verbandsplatz
    surface(eas, "River", "MilSim.Surface.Water", (0, 0), (900, SIZE_Y / 2.0, 500), 10)
    structure(eas, "Bridge_South", "DA_Terrain_Bridge", None, (0, -40000), 0.0)
    surface(eas, "Road_EastWest_South", "MilSim.Surface.Road", (0, -40000), (SIZE_X / 2.0, 300, 300), 1)
    surface(eas, "Snowfield", "MilSim.Surface.Snow", (-55000, 45000), (20000, 15000, 400), 5)
    mines = spawn(eas, unreal.MilMinefieldActor, "Minefield_North", unreal.Vector(-8000, 25000, 0))
    mines.set_editor_property("faction", make_tag("MilSim.Faction.Red"))
    mines.set_editor_property("half_extent", unreal.Vector2D(1500.0, 4000.0))
    structure(eas, "TankTrap_0", "DA_Structure_TankTrap", "Red", (-6000, 10000), 0.0)
    structure(eas, "TankTrap_1", "DA_Structure_TankTrap", "Red", (-6000, -10000), 0.0)
    depot = spawn(eas, unreal.MilDepotActor, "Depot_Blue_Aid", unreal.Vector(-85000, -20000, 0))
    depot.set_editor_property("faction", make_tag("MilSim.Faction.Blue"))
    # Baumaterial (Entscheidung des Benutzers 2026-11-05): dieses Depot hatte gar keinen Startbestand,
    # darum war auf dieser Karte kein Bauwerk mit Materialbedarf baubar (Bunker, Sandsack, MG-Stellung,
    # Unterstand, Stacheldraht, Panzersperre, Barrikade). 400 Einheiten = 10 t.
    material = unreal.MilInventoryItem()
    material.set_editor_property("supply", make_tag("MilSim.Supply.BuildMaterial"))
    material.set_editor_property("amount", 400.0)
    depot.set_editor_property("start_stock", [material])

    # Blau (Westen)
    for label, template, x, y, mount, spacing in [
        ("PlatoonIFV", "DA_Org_PlatoonIFV", -60000, 0, True, 400.0), ("Recon", "DA_Org_TeamRecon", -45000, 15000, True, 250.0),
        ("ATGM", "DA_Org_ATGMCarrierCrew", -55000, -12000, True, 250.0), ("SPG", "DA_Org_SPGCrew", -85000, 10000, True, 250.0),
        ("Mortar", "DA_Org_MortarCarrierCrew", -80000, 5000, True, 250.0), ("MLRS", "DA_Org_MLRSCrew", -90000, 15000, True, 250.0),
        ("RadarTowed", "DA_Org_RadarTowed", -75000, 25000, True, 250.0), ("CounterBattery", "DA_Org_RadarTruckCrew", -80000, 30000, True, 250.0),
        ("AAGun", "DA_Org_AAGunCrew", -65000, 20000, True, 250.0), ("SAMCommand", "DA_Org_SAMCommandCrew", -75000, -5000, True, 250.0),
        ("SAMLauncher", "DA_Org_SAMLauncherCrew", -72000, -8000, True, 250.0), ("EW", "DA_Org_EWCrew", -70000, -25000, True, 250.0),
        ("Comms", "DA_Org_CommsCrew", -78000, -28000, True, 250.0), ("CommandTeam", "DA_Org_CommandTeam", -68000, -30000, True, 250.0),
        ("BridgeLayer", "DA_Org_BridgeLayerCrew", -30000, 30000, True, 250.0), ("EngineerTank", "DA_Org_EngineerTankCrew", -25000, 10000, True, 250.0),
        ("MineClearer", "DA_Org_MineClearerCrew", -25000, 20000, True, 250.0), ("Recovery", "DA_Org_RecoveryCrew", -50000, -30000, True, 250.0),
        ("Medical", "DA_Org_MedicalTeam", -55000, -35000, True, 250.0), ("Protected", "DA_Org_SquadProtected", -40000, -20000, True, 250.0),
        ("Motorcycle", "DA_Org_TeamMotorcycle", -40000, -40000, True, 250.0), ("Quad", "DA_Org_TeamQuad", -45000, -42000, True, 250.0),
        ("SpecialForces", "DA_Org_TeamSpecialForces", -35000, -45000, True, 250.0), ("OverSnow", "DA_Org_SquadOverSnow", -60000, 45000, True, 250.0),
        ("ATGMTeam", "DA_Org_TeamATGM", -20000, 0, False, 250.0)]:
        spawner(eas, "Spawner_Blue_" + label, template, "Blue", (x, y), 0.0, spacing=spacing, mount=mount)
    # Rot (Osten)
    spawner(eas, "Spawner_Red_TankPlatoon", "DA_Org_TankPlatoon", "Red", (60000, 0), 180.0, spacing=1200.0, mount=True)
    spawner(eas, "Spawner_Red_SquadAPC", "DA_Org_SquadAPC", "Red", (50000, -20000), 180.0, mount=True)
    spawner(eas, "Spawner_Red_Mortar", "DA_Org_TeamMortar", "Red", (80000, 20000), 180.0)
    spawner(eas, "Spawner_Red_Heli", "DA_Org_SquadAir", "Red", (85000, -30000), 180.0, mount=True)
    spawner(eas, "Spawner_Red_EW", "DA_Org_EWCrew", "Red", (75000, 30000), 180.0, mount=True)

    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Karte angelegt: " + MAP_PATH)

    volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(unreal.Vector(0, 0, 0), unreal.Vector(SIZE_X, SIZE_Y, 2000))
    if volume is None:
        raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
    if not unreal.MilSimEditorLibrary.build_navigation():
        raise RuntimeError("Navigation konnte nicht gebaut werden.")
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Navigation gebaut und gespeichert: " + MAP_PATH)


create_map()
