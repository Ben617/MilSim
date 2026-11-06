"""Uebungskarte Logistik (Phase 6, P6-M7): L_Logistics_Test.

PLATZHALTER-Geometrie (Wuerfel, Gitter-Material), 1,2 km x 0,6 km, Navmesh ueber die ganze Flaeche.

Blau (Westen, Spieler):
  - Depot "Depot Blau"            x = -400 m  (Munition, Handgranaten, Panzerfaust, Kraftstoff, Ersatzteile)
  - Logistiktrupp                 x = -370 m  (Transport-Lkw, Tank-Lkw; Befehl "Versorgen", Laden/Entladen)
  - Instandsetzungstrupp          x = -370 m, Sueden (Werkstattwagen; Befehl "Instandsetzen")
  - Zug                           x = -50 m   (kaempft gegen Rot -> verbraucht Munition)
  - Gruppe (mot.) mit Jeeps       x = -150 m, Norden (Kraftstoff, Fahrzeugschaden)
Rot (Osten, KI):
  - Gruppe hinter einer Mauer     x = +150 m
  - Gruppe                        x = +300 m, Sueden
  - Depot "Depot Rot"             x = +450 m mit rotem Logistiktrupp (Logistik-KI versorgt Rot selbst; Depot einnehmbar)

Bedienung im Spiel: Logistiktrupp waehlen -> Leiste "Versorgen" -> Rechtsklick auf den eigenen Zug.
Fahrzeuge im Depot: Leiste "Laden"/"Entladen". Instandsetzungstrupp -> "Instandsetzen" -> Rechtsklick auf ein eigenes Fahrzeug.

Voraussetzung: alle create_*_content.py bis create_logistics_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_logistics_map.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_Logistics_Test"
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


def spawner(eas, label, template_name, faction, location, yaw, spacing=250.0, mount=False):
    actor = spawn(eas, unreal.MilScenarioSpawner, label, unreal.Vector(location[0], location[1], 0.0), yaw)
    actor.set_editor_property("template", load(DATA_ROOT + "/Organizations/" + template_name))
    actor.set_editor_property("faction", make_tag("MilSim.Faction." + faction))
    actor.set_editor_property("unit_spacing", spacing)
    actor.set_editor_property("spawn_in_automation_tests", True)  # Rauchtest MilSim.Game.Integration.LogisticsMap
    actor.set_editor_property("mount_on_spawn", mount)
    return actor


def item(tag, amount):
    i = unreal.MilInventoryItem()
    i.set_editor_property("supply", make_tag(tag))
    i.set_editor_property("amount", float(amount))
    return i


def depot(eas, label, name, faction, location, stock):
    actor = spawn(eas, unreal.MilDepotActor, label, unreal.Vector(location[0], location[1], 75.0))
    actor.set_editor_property("depot_name", name)
    actor.set_editor_property("faction", make_tag("MilSim.Faction." + faction))
    actor.set_editor_property("radius", 3000.0)
    actor.set_editor_property("start_stock", [item(t, a) for t, a in stock])
    return actor


STOCK = [
    ("MilSim.Supply.Ammo.Rifle", 60000), ("MilSim.Supply.Ammo.VehicleMG", 10000), ("MilSim.Supply.Ammo.Grenade", 300),
    ("MilSim.Supply.Ammo.AntiTank", 40), ("MilSim.Supply.Ammo.Launcher", 200), ("MilSim.Supply.Fuel", 20000),
    ("MilSim.Supply.SpareParts", 200),
    # Baumaterial (Entscheidung des Benutzers 2026-11-05): fehlte bisher ueberall, dadurch war jedes
    # Bauwerk mit Materialbedarf unbaubar. 600 Einheiten = 15 t; ein Depot ist kein Lkw.
    ("MilSim.Supply.BuildMaterial", 600),
]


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
    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-25000, 0, 5000))

    # Deckung (PLATZHALTER)
    spawn_box(eas, "Cover_Wall_Red", (12000, 0, 100), (60, 2500, 200))
    for i, y in enumerate([-3000, 3000]):
        spawn_box(eas, "Cover_LowWall_Blue_{}".format(i), (-2000, y, 50), (40, 1500, 100))
    for i, (x, y) in enumerate([(-42000, 3500), (-42000, 4500), (45000, 3500)]):
        spawn_box(eas, "Depot_Crates_{}".format(i), (x, y, 60), (300, 300, 120))

    # Blau
    depot(eas, "Depot_Blue", "Depot Blau", "Blue", (-40000, 0), STOCK)
    spawner(eas, "Spawner_Blue_Logistics", "DA_Org_TeamLogistics", "Blue", (-37000, 3000), 0.0)
    spawner(eas, "Spawner_Blue_Maintenance", "DA_Org_TeamMaintenance", "Blue", (-37000, -5000), 0.0)
    spawner(eas, "Spawner_Blue_Platoon", "DA_Org_Platoon", "Blue", (-5000, 0), 0.0)
    spawner(eas, "Spawner_Blue_SquadMot", "DA_Org_SquadMot", "Blue", (-15000, 15000), 0.0, mount=True)
    # Rot
    spawner(eas, "Spawner_Red_BehindWall", "DA_Org_Squad", "Red", (15000, 0), 180.0)
    spawner(eas, "Spawner_Red_South", "DA_Org_Squad", "Red", (30000, -12000), 180.0)
    depot(eas, "Depot_Red", "Depot Rot", "Red", (45000, 0), STOCK)
    spawner(eas, "Spawner_Red_Logistics", "DA_Org_TeamLogistics", "Red", (42000, -4000), 180.0)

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
