"""Uebungskarte Zurueckgestellte Punkte (Kapitel Z, Z-M7): L_Deferred_Test.

PLATZHALTER-Geometrie, 1,2 km x 0,6 km, Navmesh ueber die ganze Flaeche. Szenario: Wind 2 m/s nach Osten (Rauch treibt zum
Gegner), Schuetzenminen erlaubt.

Blau (Westen, Spieler):
  - Panzerzug (4 Panzer, aufgesessen)          x = -350 m, Mitte       (Wenden, Kanone, Koax, Nebelwurfanlage, Draht walzen)
  - Pioniertrupp + Logistiktrupp (Lkw: Minen)   x = -300 m, Sueden      (Bauvorschau, Minen verlegen, Sprengfallen, Zuenden)
  - Zug (Nebelhandgranaten)                     x = -300 m, Norden
  - Moersertrupp                                x = -400 m, Norden      (Feueranforderung Nebel)
Gelaende:
  - Stacheldraht (2 Abschnitte)                 x = -100 m, Mitte       (vom Panzer niederwalzen)
Rot (Osten, KI):
  - Panzerbesatzung (1 Panzer, aufgesessen)     x = +300 m, Mitte       (Panzerduell, Panzerfaust von der Seite)
  - Gruppe (mot.) mit Jeeps, aufgesessen        x = +250 m, Sueden
  - Gruppe im Graben                            x = +150 m, Norden
  - Pioniertrupp + Logistiktrupp                x = +350 m, Norden      (Pionier-KI legt ein Minenfeld vor der Stellung)

Voraussetzung: alle create_*_content.py bis create_deferred_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_deferred_map.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_Deferred_Test"
eal = unreal.EditorAssetLibrary

SIZE_X, SIZE_Y = 120000.0, 60000.0  # cm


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
    actor.set_editor_property("spawn_in_automation_tests", True)  # Rauchtest MilSim.Game.Integration.DeferredMap
    actor.set_editor_property("mount_on_spawn", mount)
    return actor


def structure(eas, label, asset, faction, location, yaw):
    definition = load(DATA_ROOT + "/Structures/" + asset)
    height = definition.get_editor_property("height")
    actor = spawn(eas, unreal.MilStructureActor, label, unreal.Vector(location[0], location[1], max(height, 10.0) * 0.5), yaw)
    actor.set_editor_property("definition", definition)
    actor.set_editor_property("faction", make_tag("MilSim.Faction." + faction) if faction else unreal.GameplayTag())
    return actor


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
    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-20000, 0, 5000))

    # Szenario: Wind und Schuetzenminen
    scenario = spawn(eas, unreal.MilScenarioSettingsActor, "ScenarioSettings", unreal.Vector(0, 0, 200))
    scenario.set_editor_property("wind_direction_yaw", 0.0)
    scenario.set_editor_property("wind_speed", 2.0)
    scenario.set_editor_property("anti_personnel_mines", True)
    # Blau
    spawner(eas, "Spawner_Blue_TankPlatoon", "DA_Org_TankPlatoon", "Blue", (-35000, 0), 0.0, spacing=1200.0, mount=True)
    spawner(eas, "Spawner_Blue_Pioneers", "DA_Org_TeamPioneer", "Blue", (-30000, -15000), 0.0)
    spawner(eas, "Spawner_Blue_Logistics", "DA_Org_TeamLogistics", "Blue", (-32000, -17000), 0.0)
    spawner(eas, "Spawner_Blue_Platoon", "DA_Org_Platoon", "Blue", (-30000, 15000), 0.0)
    spawner(eas, "Spawner_Blue_Mortar", "DA_Org_TeamMortar", "Blue", (-40000, 18000), 0.0)
    # Gelaende
    structure(eas, "Wire_0", "DA_Structure_Wire", "Red", (-10000, -3000), 90.0)
    structure(eas, "Wire_1", "DA_Structure_Wire", "Red", (-10000, 3000), 90.0)
    # Rot
    spawner(eas, "Spawner_Red_Tank", "DA_Org_TankCrew", "Red", (30000, 0), 180.0, mount=True)
    spawner(eas, "Spawner_Red_SquadMot", "DA_Org_SquadMot", "Red", (25000, -15000), 180.0, mount=True)
    for i, y in enumerate([12000, 18000]):
        structure(eas, "Trench_Red_{}".format(i), "DA_Structure_Trench", "Red", (15000, y), 180.0)
    spawner(eas, "Spawner_Red_Trench", "DA_Org_Squad", "Red", (15000, 15000), 180.0)
    spawner(eas, "Spawner_Red_Pioneers", "DA_Org_TeamPioneer", "Red", (35000, 20000), 180.0)
    spawner(eas, "Spawner_Red_Logistics", "DA_Org_TeamLogistics", "Red", (36000, 22000), 180.0)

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
