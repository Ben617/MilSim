"""Uebungskarte fuer Steilfeuer und Spezialisten (Kapitel Ausruestung und Spezialisierung): L_FireSupport_Test.

PLATZHALTER-Geometrie (Wuerfel, Gitter-Material), 1,2 km x 0,6 km, Navmesh ueber die ganze Flaeche.

Blau (Westen, Blick nach Osten):
  - Artillerietrupp mit Feldgeschuetz          x = -450 m   (Ziele ab 200 m, Richtschuetze nur Artillerist)
  - Moersertrupp                                x = -250 m   (Aufbau 15 s, Ziele 80 m ... 2,2 km)
  - Zug mit MG-Trupp                            x = -150 m
  - Scharfschuetzentrupp mit Funker             x = -120 m, nordwestlich (Funker: Feueranforderung ohne Rufweite)
  - Panzerabwehrtrupp, Pioniertrupp, gemischte Gruppe   x = -100 m, im Sueden bzw. Norden
Rot (Osten, Blick nach Westen):
  - Gruppe hinter einer 6 m hohen Mauer         x = +150 m   (direkt kaum zu treffen -> Moerser)
  - Gruppe im Gebaeude                          x = +250 m, Norden
  - motorisierte Gruppe mit zwei Jeeps          x = +200 m, Sueden (Panzerfaust, Sprengladung)
  - Gruppe im offenen Gelaende                  x = +450 m   (Feldgeschuetz)

Bedienung im Spiel: Verband waehlen -> Panel "Taktik" -> "Feueranforderung" bzw. Zusatzwaffe -> Rechtsklick auf das Ziel.
Ohne Funker muss der Anfordernde in Rufweite (300 m) der Waffe stehen; mit dem Scharfschuetzentrupp (Funker) geht es ueberall.

Voraussetzung: alle create_*_content.py bis create_groupings_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_firesupport_map.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_FireSupport_Test"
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


def spawn_box(eas, label, center, size_cm):
    actor = spawn(eas, unreal.StaticMeshActor, label, unreal.Vector(center[0], center[1], center[2]))
    actor.static_mesh_component.set_static_mesh(load("/Engine/BasicShapes/Cube"))
    actor.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return actor


def spawner(eas, label, template_name, faction, location, yaw, spacing=250.0):
    actor = spawn(eas, unreal.MilScenarioSpawner, label, unreal.Vector(location[0], location[1], 0.0), yaw)
    actor.set_editor_property("template", load(DATA_ROOT + "/Organizations/" + template_name))
    actor.set_editor_property("faction", make_tag("MilSim.Faction." + faction))
    actor.set_editor_property("unit_spacing", spacing)
    actor.set_editor_property("spawn_in_automation_tests", True)  # Rauchtest MilSim.Game.Integration.FireSupportMap
    return actor


def create_map():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        log("Karte existiert bereits, wird neu angelegt: " + MAP_PATH)
        eal.delete_asset(MAP_PATH)
    if not les.new_level(MAP_PATH):
        raise RuntimeError("Karte konnte nicht angelegt werden: " + MAP_PATH)

    # Boden und Licht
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
    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-30000, 0, 5000))

    # Deckung (PLATZHALTER)
    spawn_box(eas, "Cover_HighWall", (11000, 0, 300), (60, 3000, 600))          # 6 m hoch vor der Roten Gruppe 1
    spawn_box(eas, "Cover_Building", (26000, 12000, 400), (2000, 2500, 800))   # Gebaeude, Rote Gruppe 2 dahinter/daneben
    for i, y in enumerate([-3000, 3000, 9000]):
        spawn_box(eas, "Cover_LowWall_Blue_{}".format(i), (-8000, y, 50), (40, 1500, 100))  # niedrige Mauern vor Blau
    for i, (x, y) in enumerate([(18000, -12000), (21000, -17000), (40000, 3000), (42000, -3000)]):
        spawn_box(eas, "Cover_Crate_{}".format(i), (x, y, 60), (150, 150, 120))

    # Blau
    spawner(eas, "Spawner_Blue_Artillery", "DA_Org_TeamArtillery", "Blue", (-45000, -5000), 0.0)
    spawner(eas, "Spawner_Blue_Mortar", "DA_Org_TeamMortar", "Blue", (-25000, 5000), 0.0)
    spawner(eas, "Spawner_Blue_PlatoonMG", "DA_Org_PlatoonSupport", "Blue", (-15000, 0), 0.0, 300.0)
    spawner(eas, "Spawner_Blue_Sniper", "DA_Org_TeamSniper", "Blue", (-12000, 18000), 0.0)
    spawner(eas, "Spawner_Blue_AntiTank", "DA_Org_TeamAT", "Blue", (-10000, -16000), 0.0)
    spawner(eas, "Spawner_Blue_Pioneer", "DA_Org_TeamPioneer", "Blue", (-12000, -22000), 0.0)
    spawner(eas, "Spawner_Blue_MixedSquad", "DA_Org_SquadMixed", "Blue", (-10000, 12000), 0.0)
    # Rot
    spawner(eas, "Spawner_Red_BehindWall", "DA_Org_Squad", "Red", (15000, 0), 180.0)
    spawner(eas, "Spawner_Red_Building", "DA_Org_Squad", "Red", (24000, 12000), 180.0)
    spawner(eas, "Spawner_Red_Motorized", "DA_Org_SquadMot", "Red", (20000, -15000), 180.0)
    spawner(eas, "Spawner_Red_Open", "DA_Org_Squad", "Red", (45000, 0), 180.0)

    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Karte angelegt: " + MAP_PATH)

    # Navigation ueber die ganze Flaeche, in der Karte gespeichert
    volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(unreal.Vector(0, 0, 0), unreal.Vector(SIZE_X, SIZE_Y, 2000))
    if volume is None:
        raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
    if not unreal.MilSimEditorLibrary.build_navigation():
        raise RuntimeError("Navigation konnte nicht gebaut werden.")
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Navigation gebaut und gespeichert: " + MAP_PATH)


create_map()
