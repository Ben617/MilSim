"""Uebungskarte Pioniere (Kapitel Pioniere, ENG-M7): L_Engineering_Test.

PLATZHALTER-Geometrie, 1,2 km x 0,6 km, Navmesh ueber die ganze Flaeche.

Blau (Westen, Spieler):
  - Pioniertrupp                     x = -300 m  (Bauen, Sprengen, Gasse raeumen, Entschaerfen)
  - Zug                              x = -300 m, Norden
  - Gruppe (mot.) mit Jeeps          x = -350 m, Sueden (Panzersperre, Minenfeld, IED)
Gelaende zwischen den Seiten:
  - Stacheldraht (2 Abschnitte)      x = -50 m
  - Panzersperre (Hoecker)           x = -50 m, Sueden (Strasse fuer die Jeeps)
  - Panzerminenfeld (rot, verdeckt)  x = +50 m, Sueden
  - IED (Druckplatte) auf der Strasse x = -150 m, Sueden; IED (Annaeherung) x = -100 m, Norden
Rot (Osten, KI):
  - Bunker mit Gruppe                x = +150 m
  - Grabenabschnitte mit Gruppe      x = +150 m, Norden
  - Gruppe im Gebaeude               x = +250 m, Sueden

Voraussetzung: alle create_*_content.py bis create_engineering_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_engineering_map.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_Engineering_Test"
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
    actor.set_editor_property("spawn_in_automation_tests", True)  # Rauchtest MilSim.Game.Integration.EngineeringMap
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

    # Blau
    spawner(eas, "Spawner_Blue_Pioneers", "DA_Org_TeamPioneer", "Blue", (-30000, 0), 0.0)
    spawner(eas, "Spawner_Blue_Platoon", "DA_Org_Platoon", "Blue", (-30000, 12000), 0.0)
    spawner(eas, "Spawner_Blue_SquadMot", "DA_Org_SquadMot", "Blue", (-35000, -15000), 0.0, mount=True)
    # Sperren und Kampfmittel (rot)
    structure(eas, "Wire_0", "DA_Structure_Wire", "Red", (-5000, 8000), 90.0)
    structure(eas, "Wire_1", "DA_Structure_Wire", "Red", (-5000, 18000), 90.0)
    structure(eas, "TankTrap_Road", "DA_Structure_TankTrap", "Red", (-5000, -15000), 0.0)
    mines = spawn(eas, unreal.MilMinefieldActor, "Minefield_South", unreal.Vector(5000, -15000, 0))
    mines.set_editor_property("faction", make_tag("MilSim.Faction.Red"))
    mines.set_editor_property("half_extent", unreal.Vector2D(1000.0, 2500.0))
    for label, location, proximity in [("IED_Road", (-15000, -15000), False), ("IED_North", (-10000, 12000), True)]:
        ied = spawn(eas, unreal.MilIEDActor, label, unreal.Vector(location[0], location[1], 0))
        ied.set_editor_property("faction", make_tag("MilSim.Faction.Red"))
        ied.set_editor_property("proximity_trigger", proximity)
    # Rot
    structure(eas, "Bunker_Red", "DA_Structure_Bunker", "Red", (15000, 0), 180.0)
    spawner(eas, "Spawner_Red_Bunker", "DA_Org_Squad", "Red", (15000, 0), 180.0, spacing=150.0)
    for i, y in enumerate([9000, 21000]):
        structure(eas, "Trench_Red_{}".format(i), "DA_Structure_Trench", "Red", (15000, y), 180.0)
    spawner(eas, "Spawner_Red_Trench", "DA_Org_Squad", "Red", (15000, 15000), 180.0)
    structure(eas, "Building_Red", "DA_Structure_Building", "Red", (25000, -15000), 180.0)
    spawner(eas, "Spawner_Red_Building", "DA_Org_Squad", "Red", (25000, -15000), 180.0, spacing=200.0)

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
