"""Kapitel W Weltbau (W-M1): Weltbeschreibung DA_World_Test und Uebungskarte L_World_Test.

Die Weltbeschreibung (`UMilWorldDescription`) ist die eine Datenquelle fuer Hand-Karten und spaeter fuer den Generator
(W-M5 ff.): Hoehenfeld, Flaechenkarte (Untergrund je Zelle), Strassen, Bauwerke, Aufstellungsraeume und Ziele.
`DA_World_Test` baut die bisherige flache Uebungskarte als Beschreibung nach und ergaenzt Relief:

- 1,6 x 1,2 km, Hoehenraster 8 m, Flaechenkarte 16 m
- Huegel in der Mitte (Radius 250 m, 45 m hoch) fuer Hinterhangstellungen, flacher Ruecken im Nordosten
- Flaechen: offenes Gelaende, Wald im Norden, Schlamm im Sueden, Schnee auf dem Huegel
- Landstrasse West-Ost, Feldweg nach Norden; Gehoeft (Bauernhaus, Scheune) am Weg
- Aufstellungsraeume West (Seite 0) und Ost (Seite 1), Ziel auf dem Huegel

Die Karte `L_World_Test` enthaelt keinen Bodenbelag: Gelaende, Strassen und Bauwerke entstehen beim Start aus der
Beschreibung (`AMilWorldActor`), das Navmesh waechst zur Laufzeit (RuntimeGeneration=Dynamic).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_world_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
WORLD_PATH = DATA_ROOT + "/Worlds"
MAP_PATH = "/Game/MilSim/Maps/L_World_Test"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

SIZE_X, SIZE_Y = 1600.0, 1200.0  # m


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


def road(points, road_class, width=0.0):
    entry = unreal.MilWorldRoad()
    entry.set_editor_property("points", [unreal.Vector2D(x * 100.0, y * 100.0) for x, y in points])
    entry.set_editor_property("road_class", road_class)
    entry.set_editor_property("width", width)
    return entry


def structure(asset, x, y, yaw=0.0):
    entry = unreal.MilWorldStructure()
    entry.set_editor_property("definition", load(DATA_ROOT + "/Structures/" + asset))
    entry.set_editor_property("location", unreal.Vector2D(x * 100.0, y * 100.0))
    entry.set_editor_property("yaw", yaw)
    return entry


def zone(side, x, y, ex, ey, name):
    entry = unreal.MilWorldZone()
    entry.set_editor_property("side", side)
    entry.set_editor_property("center", unreal.Vector2D(x * 100.0, y * 100.0))
    entry.set_editor_property("extent", unreal.Vector2D(ex * 100.0, ey * 100.0))
    entry.set_editor_property("display_name", unreal.Text(name))
    return entry


def create_description():
    world = get_or_create(WORLD_PATH, "DA_World_Test", unreal.MilWorldDescription)
    world.set_editor_property("display_name", unreal.Text("Uebungswelt Huegelland"))
    world.set_editor_property("center", unreal.Vector2D(0.0, 0.0))
    # Raster anlegen: Hoehen alle 8 m, Flaechenkarte alle 16 m, Grundflaeche offenes Gelaende
    world.init_grid(SIZE_X, SIZE_Y, 8.0, 16.0, make_tag("MilSim.Surface.Terrain"))
    # Relief: flache Grundebene (10 m ueber Null), ein Huegel in der Mitte, ein Ruecken im Nordosten
    world.add_hill(unreal.Vector2D(0.0, 0.0), SIZE_X * 100.0, 1000.0)      # sanfte Grundwoelbung
    world.add_hill(unreal.Vector2D(0.0, 0.0), 25000.0, 4500.0)             # Huegel Mitte: 250 m Radius, 45 m hoch
    world.add_hill(unreal.Vector2D(45000.0, 35000.0), 20000.0, 2500.0)     # Ruecken Nordost
    # Flaechen
    world.paint_surface_rect(make_tag("MilSim.Surface.Forest"), unreal.Vector2D(-40000.0, 40000.0), unreal.Vector2D(20000.0, 12000.0))
    world.paint_surface_rect(make_tag("MilSim.Surface.Mud"), unreal.Vector2D(20000.0, -45000.0), unreal.Vector2D(25000.0, 10000.0))
    world.paint_surface_rect(make_tag("MilSim.Surface.Snow"), unreal.Vector2D(0.0, 0.0), unreal.Vector2D(12000.0, 12000.0))
    # Strassen und Bauwerke
    world.set_editor_property("roads", [
        road([(-780, -200), (-300, -200), (0, -260), (300, -200), (780, -200)], 1),
        road([(0, -260), (60, 100), (120, 380)], 3),
    ])
    world.set_editor_property("structures", [
        structure("DA_Building_Farmhouse", 90, 180, 0.0),
        structure("DA_Building_Barn", 150, 220, 90.0),
        structure("DA_Building_House", -320, -260, 0.0),
    ])
    world.set_editor_property("zones", [
        zone(0, -650, -100, 100, 150, "Aufstellungsraum West"),
        zone(1, 650, -100, 100, 150, "Aufstellungsraum Ost"),
        zone(-1, 0, 0, 60, 60, "Ziel: Huegel"),
    ])
    save(world)
    log("Weltbeschreibung angelegt: {} x {} m".format(SIZE_X, SIZE_Y))
    return world


def create_map(world):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        log("Karte existiert bereits, wird neu angelegt: " + MAP_PATH)
        eal.delete_asset(MAP_PATH)
    if not les.new_level(MAP_PATH):
        raise RuntimeError("Karte konnte nicht angelegt werden: " + MAP_PATH)

    def spawn(cls, label, location, yaw=0.0):
        actor = eas.spawn_actor_from_class(cls, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        if actor is None:
            raise RuntimeError("Actor konnte nicht erzeugt werden: " + label)
        actor.set_actor_label(label)
        return actor

    builder = spawn(unreal.MilWorldActor, "WorldBuilder", unreal.Vector(0, 0, 0))
    builder.set_editor_property("description", world)
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 10000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    spawn(unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 5000))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    spawn(unreal.PlayerStart, "PlayerStart", unreal.Vector(-60000, -20000, 12000))
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    # Navmesh-Bereich ueber die ganze Karte; gebaut wird zur Laufzeit (das Gelaende entsteht erst beim Start)
    volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(unreal.Vector(0, 0, 4000), unreal.Vector(SIZE_X * 100.0, SIZE_Y * 100.0, 20000))
    if volume is None:
        raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Karte angelegt: " + MAP_PATH)


def main():
    world = create_description()
    create_map(world)
    log("Kapitel W: Weltbeschreibung und Uebungskarte angelegt (W-M1)")


main()
