"""Kapitel W (W-M8): leere Grundkarte L_World_Runtime und Karteninfo DA_Map_Generated.

In dieser Karte steht nichts ausser Licht, Himmel, PlayerStart, Weltbauer-Actor (ohne Beschreibung) und einem grossen
NavMeshBoundsVolume. Die Welt entsteht beim Start aus der Aufstellung: Startwert und Parameter -> Generator ->
Weltbauer (`UMilScenarioSubsystem::BuildScenario`). Die Aufstellungsraeume kommen aus dem Generator, deshalb hat die
Karteninfo keine.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_world_runtime.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_World_Runtime"
MAP_INFO = "DA_Map_Generated"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

# Groesster erlaubter Kartenrand (das Menue begrenzt die Groesse darunter)
MAX_SIZE = 10000.0  # m


def log(msg):
    unreal.log("[MilSim] " + msg)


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


def create_map():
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

    # Weltbauer ohne Beschreibung: die Welt kommt beim Start aus der Aufstellung
    spawn(unreal.MilWorldActor, "WorldBuilder", unreal.Vector(0, 0, 0))
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000), unreal.Rotator(roll=0.0, pitch=-45.0, yaw=20.0))
    sun.set_actor_label("Sun")
    spawn(unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 20000))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    spawn(unreal.PlayerStart, "PlayerStart", unreal.Vector(0, 0, 20000))
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(
        unreal.Vector(0, 0, 10000), unreal.Vector(MAX_SIZE * 100.0, MAX_SIZE * 100.0, 60000))
    if volume is None:
        raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
    if not les.save_current_level() or not les.load_level(MAP_PATH):
        raise RuntimeError("Karte konnte nicht gespeichert bzw. geladen werden.")
    # Grosse Navmesh-Kacheln (die Karte deckt bis 10 x 10 km ab); gebaut wird nur um die Rufer
    found = 0
    for actor in eas.get_all_level_actors():
        if isinstance(actor, unreal.RecastNavMesh):
            actor.set_editor_property("tile_size_uu", 12800.0)
            found += 1
    if found == 0:
        raise RuntimeError("Keine Navigationsdaten gefunden.")
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Grundkarte angelegt: {} ({} Navigationsdaten)".format(MAP_PATH, found))


def create_map_info():
    info = get_or_create(DATA_ROOT + "/Maps", MAP_INFO, unreal.MilMapInfo)
    info.set_editor_property("map_package", MAP_PATH)
    info.set_editor_property("display_name", unreal.Text("Karte generieren"))
    info.set_editor_property("description", unreal.Text(
        "Leere Grundkarte: Die Welt wird beim Start aus Startwert und Parametern erzeugt (Gelaende, Fluesse, Orte, "
        "Strassen, Wald). Die Aufstellungsraeume kommen aus dem Generator."))
    info.set_editor_property("size_meters", unreal.Vector2D(3000.0, 3000.0))
    info.set_editor_property("zones", [])
    info.set_editor_property("suppress_map_spawners", True)
    if not eal.save_loaded_asset(info, only_if_is_dirty=False):
        raise RuntimeError("Karteninfo konnte nicht gespeichert werden.")
    log("Karteninfo angelegt: " + MAP_INFO)
    return info


def main():
    create_map_info()
    create_map()
    log("Kapitel W: Grundkarte fuer die Generierung zur Laufzeit angelegt (W-M8)")


main()
