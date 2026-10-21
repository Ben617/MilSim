"""Kapitel W (W-M3): grosse Karte DA_World_Brigade und L_World_Brigade (20 x 40 km, Brigadeebene).

Groesse nach der Entscheidung des Benutzers (docs/CONCEPT_WORLD.md 9/10): Brigade 12-20 km Gefechtsbreite, Tiefe das
2- bis 4-Fache - also 20 km breit (Ost-West) und 40 km tief (Nord-Sued). Hoehenraster 16 m (1251 x 2501 Stuetzstellen,
rund 6 MB), Flaechenkarte 64 m.

Gelaende (PLATZHALTER bis zum Generator aus W-M5): Huegelland aus wenigen Sinuswellen, dazu einige Hoehenruecken.
Flaechen: Waldstuecke, Sumpf in der Niederung, offene Felder. Eine Fernstrasse Nord-Sued und zwei Landstrassen Ost-West;
Aufstellungsraeume Nord (Seite 0) und Sued (Seite 1) nach den Gefechtsbreiten einer Brigade (20 km breit), Ziele in der
Mitte. Die Karte streamt: Gelaende und Navmesh entstehen nur um die Einheiten (W-M3).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_world_brigade.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
WORLD_PATH = DATA_ROOT + "/Worlds"
MAP_PATH = "/Game/MilSim/Maps/L_World_Brigade"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

SIZE_X, SIZE_Y = 20000.0, 40000.0  # m (Ost-West x Nord-Sued)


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


def zone(side, x, y, ex, ey, name):
    entry = unreal.MilWorldZone()
    entry.set_editor_property("side", side)
    entry.set_editor_property("center", unreal.Vector2D(x * 100.0, y * 100.0))
    entry.set_editor_property("extent", unreal.Vector2D(ex * 100.0, ey * 100.0))
    entry.set_editor_property("display_name", unreal.Text(name))
    return entry


def create_description():
    world = get_or_create(WORLD_PATH, "DA_World_Brigade", unreal.MilWorldDescription)
    world.set_editor_property("display_name", unreal.Text("Brigadegefechtsstand 20 x 40 km (Platzhalter)"))
    world.set_editor_property("center", unreal.Vector2D(0.0, 0.0))
    world.init_grid(SIZE_X, SIZE_Y, 16.0, 64.0, make_tag("MilSim.Surface.Terrain"))
    # Platzhalter-Relief: Huegelland, Wellenlaenge 3 km, 60 m Amplitude
    world.fill_placeholder_relief(2026, 60.0, 3000.0)
    # Markante Hoehen: ein Ruecken in der Mitte (Ziel) und zwei Kuppen an den Flanken
    world.add_hill(unreal.Vector2D(0.0, 0.0), 300000.0, 12000.0)
    world.add_hill(unreal.Vector2D(-600000.0, 800000.0), 250000.0, 9000.0)
    world.add_hill(unreal.Vector2D(700000.0, -900000.0), 250000.0, 9000.0)
    # Flaechen (in cm): Waldstuecke, Sumpf in der Niederung
    world.paint_surface_rect(make_tag("MilSim.Surface.Forest"), unreal.Vector2D(-400000.0, 400000.0), unreal.Vector2D(250000.0, 200000.0))
    world.paint_surface_rect(make_tag("MilSim.Surface.Forest"), unreal.Vector2D(500000.0, -500000.0), unreal.Vector2D(300000.0, 250000.0))
    world.paint_surface_rect(make_tag("MilSim.Surface.Mud"), unreal.Vector2D(-200000.0, -1200000.0), unreal.Vector2D(350000.0, 150000.0))
    # Strassennetz (m): Fernstrasse Nord-Sued, zwei Landstrassen Ost-West
    world.set_editor_property("roads", [
        road([(0, -19500), (-500, -10000), (300, 0), (-200, 10000), (0, 19500)], 0),
        road([(-9800, 6000), (-3000, 5000), (2000, 6500), (9800, 6000)], 1),
        road([(-9800, -7000), (-2000, -6000), (3000, -7500), (9800, -7000)], 1),
    ])
    # Aufstellungsraeume einer Brigade: 20 km breit, rund 5 km tief, an den Schmalseiten
    world.set_editor_property("zones", [
        zone(0, 0, 16000, 9000, 2500, "Aufstellungsraum Nord"),
        zone(1, 0, -16000, 9000, 2500, "Aufstellungsraum Sued"),
        zone(-1, 0, 0, 2000, 2000, "Ziel: Hoehenruecken Mitte"),
        zone(-1, 0, 6000, 1500, 800, "Ziel: Strassenkreuz Nord"),
    ])
    # Streaming: Gelaende nur um die Einheiten, Navmesh nur um die Rufer
    world.set_editor_property("stream_terrain", True)
    world.set_editor_property("near_radius", 150000.0)     # 1,5 km voll aufgeloest mit Kollision
    world.set_editor_property("far_radius", 500000.0)      # 5 km grob sichtbar
    world.set_editor_property("nav_invoker_radius", 80000.0)
    save(world)
    log("Weltbeschreibung Brigade angelegt: {} x {} km".format(SIZE_X / 1000.0, SIZE_Y / 1000.0))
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
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000), unreal.Rotator(roll=0.0, pitch=-45.0, yaw=20.0))
    sun.set_actor_label("Sun")
    spawn(unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 20000))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    spawn(unreal.PlayerStart, "PlayerStart", unreal.Vector(0, 1550000, 30000))
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    # Navmesh-Bereich ueber die ganze Karte; gebaut werden nur die Kacheln um die Rufer (W-M3)
    volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(
        unreal.Vector(0, 0, 10000), unreal.Vector(SIZE_X * 100.0, SIZE_Y * 100.0, 60000))
    if volume is None:
        raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    # Grosse Navmesh-Kacheln: bei 10 m (Standard) verlangt eine Karte dieser Groesse Millionen Kacheln je Agent - die
    # Engine kappt das und warnt. Mit 128 m sind es rund 390 000, und gebaut werden ohnehin nur die um die Rufer.
    # Die Navigationsdaten-Actors entstehen erst beim Laden der gespeicherten Karte, deshalb noch einmal laden.
    if not les.load_level(MAP_PATH):
        raise RuntimeError("Karte konnte nicht geladen werden: " + MAP_PATH)
    found = 0
    for actor in eas.get_all_level_actors():
        if isinstance(actor, unreal.RecastNavMesh):
            actor.set_editor_property("tile_size_uu", 12800.0)
            found += 1
    if found == 0:
        raise RuntimeError("Keine Navigationsdaten gefunden - Kachelgroesse nicht gesetzt.")
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Karte angelegt: {} ({} Navigationsdaten mit 128-m-Kacheln)".format(MAP_PATH, found))


def main():
    world = create_description()
    create_map(world)
    log("Kapitel W: grosse Karte angelegt (W-M3)")


main()
