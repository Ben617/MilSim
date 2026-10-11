"""Legt die Phase-3-Inhalte von MilSim an (idempotent).

- Stress-Karte /Game/MilSim/Maps/L_Phase3_Stress fuer die Belastungstests (P3-M1): 2,4 x 2,4 km Boden (seit P3-M5),
  Hindernisfeld (Gebaeude, Mauern) zwischen den Fronten, Navmesh-Volumen, Navmesh gebaut und gespeichert.
  Verbaende erzeugt UMilBenchmarkSubsystem: beim Spielstart ueber den Szenario-Actor (5 000 Soldaten, Fight; in
  automatisierten Tests inaktiv) oder per Konsole (MilSim.Bench.Run / MilSim.Bench.Spawn).

Voraussetzung: create_phase1_content.py wurde ausgefuehrt (Data Assets).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase3_content.py" -unattended -nopause -nosplash

Eine bestehende Karte wird nicht neu aufgesetzt (RECREATE_MAP = True setzt sie neu auf); Boden und Navmesh-Volumen
werden aber auf die unten angegebene Groesse gebracht (Erweiterung P3-M5 fuer den Lastfall "Far").
"""

import unreal

STRESS_MAP_PATH = "/Game/MilSim/Maps/L_Phase3_Stress"
RECREATE_MAP = False

# Belegter Bereich laut UMilBenchmarkSubsystem: Fronten bei x = -/+180 m (Lastfall Far: -/+650 m), bis 12 Spalten
# (y +-330 m), bis 8 Reihen nach hinten (|x| <= 1 000 m) -> Navmesh-Volumen 2 200 m x 1 000 m, Boden 2,4 km
FLOOR_SIZE_M = 2400.0
NAV_BOUNDS_CENTER = unreal.Vector(0, 0, 0)
NAV_BOUNDS_SIZE = unreal.Vector(220000, 100000, 2000)

eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def spawn(eas, cls, label, location, yaw=0.0):
    actor = eas.spawn_actor_from_class(cls, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if actor is None:
        raise RuntimeError("Actor konnte nicht erzeugt werden: " + label)
    actor.set_actor_label(label)
    return actor


def spawn_box(eas, label, center, size_cm):
    """Quader aus /Engine/BasicShapes/Cube (100 cm) mit gegebener Groesse; Mittelpunkt in center."""
    actor = spawn(eas, unreal.StaticMeshActor, label, unreal.Vector(center[0], center[1], center[2]))
    actor.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube"))
    actor.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return actor


def create_stress_map():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(STRESS_MAP_PATH) and not RECREATE_MAP:
        log("Stress-Karte existiert bereits, wird nicht veraendert: " + STRESS_MAP_PATH)
        return
    if eal.does_asset_exist(STRESS_MAP_PATH):
        eal.delete_asset(STRESS_MAP_PATH)
    if not les.new_level(STRESS_MAP_PATH):
        raise RuntimeError("Stress-Karte konnte nicht angelegt werden")

    # PLATZHALTER-Boden
    floor = spawn(eas, unreal.StaticMeshActor, "Floor_Placeholder", unreal.Vector(0, 0, 0))
    floor.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Plane"))
    floor.static_mesh_component.set_material(0, eal.load_asset("/Engine/EngineMaterials/WorldGridMaterial"))
    floor.set_actor_scale3d(unreal.Vector(FLOOR_SIZE_M, FLOOR_SIZE_M, 1.0))

    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    spawn(eas, unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(eas, unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 500))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-30000, 0, 3000))

    # Hindernisfeld zwischen den Fronten (|x| < 150 m): Gebaeude 15 x 15 x 6 m auf 60-m-Raster, versetzt je Spalte
    count = 0
    for col, x in enumerate((-12000, -6000, 0, 6000, 12000)):
        offset = 3000 if col % 2 else 0
        for row in range(12):
            y = -33000 + row * 6000 + offset
            spawn_box(eas, "Stress_Building_{}_{}".format(col, row), (x, y, 300), (1500, 1500, 600))
            count += 1
    # Niedrige Mauern (1 m) quer zur Front auf beiden Seiten des Feldes
    for side, x in enumerate((-15000, 15000)):
        for row in range(8):
            y = -28000 + row * 8000
            spawn_box(eas, "Stress_LowWall_{}_{}".format(side, row), (x, y, 50), (40, 2000, 100))
            count += 1
    log("{} Hindernisse angelegt".format(count))

    if not les.save_current_level():
        raise RuntimeError("Stress-Karte konnte nicht gespeichert werden.")
    log("Stress-Karte angelegt: " + STRESS_MAP_PATH)


def ensure_nav(map_path):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(map_path):
        raise RuntimeError("Karte konnte nicht geladen werden: " + map_path)
    actors = eas.get_all_level_actors()
    # Boden auf Sollgroesse bringen (Erweiterung bestehender Karten)
    for a in actors:
        if a.get_actor_label() == "Floor_Placeholder" and a.get_actor_scale3d().x < FLOOR_SIZE_M:
            a.set_actor_scale3d(unreal.Vector(FLOOR_SIZE_M, FLOOR_SIZE_M, 1.0))
            log("Boden auf {} m erweitert".format(FLOOR_SIZE_M))
    # Zu kleines Navmesh-Volumen ersetzen
    for a in actors:
        if isinstance(a, unreal.NavMeshBoundsVolume):
            origin, extent = a.get_actor_bounds(False)
            if extent.x * 2.0 < NAV_BOUNDS_SIZE.x - 100.0:
                eas.destroy_actor(a)
                log("Zu kleines NavMeshBoundsVolume ersetzt")
    if not [a for a in eas.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume)]:
        volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(NAV_BOUNDS_CENTER, NAV_BOUNDS_SIZE)
        if volume is None:
            raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
        log("NavMeshBoundsVolume angelegt")
    if not unreal.MilSimEditorLibrary.build_navigation():
        raise RuntimeError("Navigation konnte nicht gebaut werden: " + map_path)
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden: " + map_path)
    log("Navigation gebaut und gespeichert: " + map_path)


def ensure_scenario_actor(map_path):
    """Szenario-Actor (erzeugt beim Spielstart 5 000 Soldaten im Lastfall Fight; in Tests inaktiv)."""
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(map_path):
        raise RuntimeError("Karte konnte nicht geladen werden: " + map_path)
    if [a for a in eas.get_all_level_actors() if isinstance(a, unreal.MilBenchmarkScenarioActor)]:
        log("Szenario-Actor bereits vorhanden.")
        return
    spawn(eas, unreal.MilBenchmarkScenarioActor, "BenchmarkScenario_Fight5000", unreal.Vector(0, 0, 200))
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden: " + map_path)
    log("Szenario-Actor angelegt (5 000 Soldaten, Fight).")


def main():
    create_stress_map()
    ensure_nav(STRESS_MAP_PATH)
    ensure_scenario_actor(STRESS_MAP_PATH)
    log("Fertig.")


main()
