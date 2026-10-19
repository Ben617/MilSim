"""Uebungskarte Ortschaft (Kapitel Strukturen, H-M6): L_Settlement_Test.

PLATZHALTER-Geometrie, 1,2 km x 0,8 km, Navmesh ueber die ganze Flaeche. Fluss (Wasser, Nord-Sued) bei x = -150 m mit
Strassen- (30 t) und Fussgaengerbruecke; oestlich davon ein Dorf aus Bausteinen (Strassenzug, Kreuzung, Dorfkern, Gehoeft,
Industriegebiet, zweiter Strassenzug) und ein Waldstueck, zusammen rund 30 Gebaeude; ein Gehoeft westlich des Flusses.

Blau (Westen, Spieler): Zug, Zug (mot.), Panzerzug, Pioniertrupp mit Logistiktrupp (x = -400 m)
Rot (KI): zwei Gruppen und ein MG-Trupp im Dorf (besetzen Gebaeude, ab H-M7 selbststaendig)

Voraussetzung: create_structures_content.py, create_settlement_content.py, create_deferred_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_settlement_map.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_Settlement_Test"
eal = unreal.EditorAssetLibrary

SIZE_X, SIZE_Y = 120000.0, 80000.0  # cm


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
    actor.set_editor_property("spawn_in_automation_tests", True)  # Rauchtest MilSim.Game.Integration.SettlementMap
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


def place_block(eas, name, ox, oy, yaw):
    import math
    block = load(DATA_ROOT + "/Settlements/" + name)
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    for i, e in enumerate(block.get_editor_property("entries")):
        off = e.get_editor_property("offset")
        x, y = ox + c * off.x - s * off.y, oy + s * off.x + c * off.y
        definition = e.get_editor_property("structure")
        height = max(definition.get_editor_property("height"), 10.0)
        floors = definition.get_editor_property("floors")
        if floors > 0:
            height = floors * definition.get_editor_property("floor_height")
        actor = spawn(eas, unreal.MilStructureActor, "{}_{}".format(name, i), unreal.Vector(x, y, height * 0.5), yaw + e.get_editor_property("yaw"))
        actor.set_editor_property("definition", definition)
    for i, r in enumerate(block.get_editor_property("roads")):
        off = r.get_editor_property("offset")
        half = r.get_editor_property("half_extent")
        x, y = ox + c * off.x - s * off.y, oy + s * off.x + c * off.y
        volume = surface(eas, "{}_Road{}".format(name, i), "MilSim.Surface.Road", (x, y), (half.x, half.y, 300.0), 1)
        volume.set_actor_rotation(unreal.Rotator(0.0, 0.0, yaw + r.get_editor_property("yaw")), False)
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

    # Fluss (Wasser) und Strassen ausserhalb der Bausteine
    surface(eas, "River", "MilSim.Surface.Water", (-15000, 0), (1200, SIZE_Y / 2.0, 500), 10)
    surface(eas, "Road_West", "MilSim.Surface.Road", (-45000, 0), (28000, 300, 300), 1)
    surface(eas, "Road_BridgeToVillage", "MilSim.Surface.Road", (-6000, 0), (9000, 300, 300), 1)
    # Ortschaft aus Bausteinen (Ort in m, Drehung)
    for name, x, y, yaw in [("DA_Settlement_BridgeSite", -150, 0, 0), ("DA_Settlement_Street", 30, 0, 0), ("DA_Settlement_Crossing", 110, 0, 0),
                            ("DA_Settlement_Village", 110, 90, 0), ("DA_Settlement_Farm", 30, -75, 0), ("DA_Settlement_Industry", 220, -70, 0),
                            ("DA_Settlement_Street", 220, 40, 0), ("DA_Settlement_Farm", -260, -150, 0)]:
        place_block(eas, name, x * 100.0, y * 100.0, yaw)
    structure(eas, "Woods_East", "DA_Terrain_Woods", None, (22000, 9000), 0.0)
    # Blau
    spawner(eas, "Spawner_Blue_Platoon", "DA_Org_Platoon", "Blue", (-40000, 12000), 0.0)
    spawner(eas, "Spawner_Blue_PlatoonMot", "DA_Org_PlatoonMot", "Blue", (-42000, -2000), 0.0, mount=True)
    spawner(eas, "Spawner_Blue_TankPlatoon", "DA_Org_TankPlatoon", "Blue", (-45000, -15000), 0.0, spacing=1200.0, mount=True)
    spawner(eas, "Spawner_Blue_Pioneers", "DA_Org_TeamPioneer", "Blue", (-38000, 25000), 0.0)
    spawner(eas, "Spawner_Blue_Logistics", "DA_Org_TeamLogistics", "Blue", (-40000, 28000), 0.0)
    # Rot
    spawner(eas, "Spawner_Red_Squad1", "DA_Org_Squad", "Red", (3000, 0), 180.0)
    spawner(eas, "Spawner_Red_Squad2", "DA_Org_Squad", "Red", (11000, 3000), 180.0)
    spawner(eas, "Spawner_Red_MG", "DA_Org_TeamMG", "Red", (11000, -3000), 180.0)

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
