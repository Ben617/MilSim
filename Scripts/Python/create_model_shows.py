"""Modellschauen (Kapitel FM): Abnahmekarten mit allen Modellen einer Gattung in einer Reihe.

- L_FM_Naval (Schiffsschau): alle Zeilen mit layout = "ship" aus Data/Art/Vehicles/models.csv auf dem Wasser. Die
  Schiffe liegen ueber FMilVehicleModel::ZOffset mit dem Tiefgang im Wasser. Wasser M_NavalWater: deckend und glatt
  (PLATZHALTER ohne Wellen, Schaum und Kielwasser; deckend, damit Schatten und Spiegelungen auf dem Wasser liegen -
  das halbtransparente M_WaterPlaceholder liess die Schiffe schweben).
- L_FM_Air (Flugzeugschau): alle Zeilen mit layout = "plane" oder "heli" am Boden auf einem Vorfeld
  (M_AirfieldGround, PLATZHALTER: Beton ohne Fugen und Markierungen).

Aufbau wie das Fotostudio (AMilStudioActor, Spieldarstellung ohne Simulation), nach Groesse sortiert (klein links).
Blicke: 0 Ueberblick, 1 Ueberblick flach, ab 2 je Modell in der Reihenfolge der Reihe (Konsole MilSim.Studio.View <n>,
Lichtlagen MilSim.Studio.Light <n>). Die Liste der Blicke steht nach dem Lauf im Log.

Ausfuehren (Editor geschlossen; nach import_vehicle_models.py):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_model_shows.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import csv

import unreal

MODELS_CSV = "D:/MilSimClaude/Data/Art/Vehicles/models.csv"
MATERIALS = "/Game/MilSim/Materials"
GROUND_SIZE_M = 60000.0

SHOWS = [
    dict(name="Schiffsschau", map="/Game/MilSim/Maps/L_FM_Naval", label="NavalStudio", layouts=("ship",),
         size=lambda r: float(r["length_m"]), spacing_cm=6000.0,
         ground=dict(name="M_NavalWater", color=(0.07, 0.13, 0.16), roughness=0.3)),
    dict(name="Flugzeugschau", map="/Game/MilSim/Maps/L_FM_Air", label="AirStudio", layouts=("plane", "heli"),
         size=lambda r: max(float(r["length_m"]), float(r["width_m"])), spacing_cm=7000.0,
         ground=dict(name="M_AirfieldGround", color=(0.2, 0.2, 0.19), roughness=0.8)),
]

eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim Modellschau] " + msg)


def find_definition(name):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    path = unreal.MilVehicleDefinition.static_class().get_path_name()
    package, cname = path.split(".")
    for d in reg.get_assets_by_class(unreal.TopLevelAssetPath(package, cname)):
        if str(d.asset_name) == name:
            return eal.load_asset(str(d.package_name))
    return None


def ensure_flat_material(spec):
    """Einfarbiges deckendes Material (Grundfarbe linear, Rauheit)."""
    mel = unreal.MaterialEditingLibrary
    path = MATERIALS + "/" + spec["name"]
    if eal.does_asset_exist(path):
        # wiederverwenden (die Karte verweist darauf; Loeschen schluege fehl), Ausdruecke neu aufbauen
        material = eal.load_asset(path)
        mel.delete_all_material_expressions(material)
    else:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        material = tools.create_asset(spec["name"], MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    color = mel.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -400, 0)
    color.set_editor_property("constant", unreal.LinearColor(*spec["color"], 1.0))
    rough = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 200)
    rough.set_editor_property("r", spec["roughness"])
    for node, prop in ((color, unreal.MaterialProperty.MP_BASE_COLOR), (rough, unreal.MaterialProperty.MP_ROUGHNESS)):
        if not mel.connect_material_property(node, "", prop):
            raise RuntimeError(spec["name"] + ": Verbindung fehlgeschlagen")
    material.set_editor_property("used_with_nanite", True)
    mel.recompile_material(material)
    if not eal.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(spec["name"] + " konnte nicht gespeichert werden")
    return material


def ground_plane(eas, label, material):
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    actor.set_actor_label(label)
    comp = actor.static_mesh_component
    comp.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Plane"))
    comp.set_material(0, material)
    # Abfrage-Kollision: die Kamera haelt ihren Fokus auf dem Boden (Spieltest 2026-11-13)
    comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
    actor.set_actor_scale3d(unreal.Vector(GROUND_SIZE_M, GROUND_SIZE_M, 1.0))
    return actor


def view(name, distance, pitch, yaw, vehicle=-1):
    v = unreal.MilStudioView()
    v.set_editor_property("name", name)
    v.set_editor_property("distance", distance)
    v.set_editor_property("pitch", pitch)
    v.set_editor_property("yaw", yaw)
    v.set_editor_property("vehicle", vehicle)
    return v


def create_show(show, rows):
    entries = []
    for row in sorted((r for r in rows if r["layout"] in show["layouts"]), key=show["size"]):
        definition = find_definition(row["id"])
        if definition is None:
            log("Definition fehlt: " + row["id"])
            continue
        entries.append((row, definition))

    material = ensure_flat_material(show["ground"])
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(show["map"]):
        eal.delete_asset(show["map"])
    if not les.new_level(show["map"]):
        raise RuntimeError("Karte konnte nicht angelegt werden: " + show["map"])
    ground_plane(eas, "Ground", material)
    # Licht fuer die Editoransicht (Spieltest 2026-11-13: Schau ohne Lichtquelle); im Spiel schaltet das
    # Szenenbild (UMilSceneLookSubsystem) sie ab und setzt eigene, drehbare Lichter
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
    sky.set_actor_label("SkyLight")
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-20000, 0, 2000))
    start.set_actor_label("PlayerStart")

    studio = eas.spawn_actor_from_class(unreal.MilStudioActor, unreal.Vector(0, 0, 0))
    studio.set_actor_label(show["label"])
    studio.set_editor_property("vehicles", [d for _, d in entries])
    studio.set_editor_property("spacing", show["spacing_cm"])
    studio.set_editor_property("models", [])
    studio.set_editor_property("structures", [])
    width_cm = show["spacing_cm"] * max(len(entries) - 1, 1)
    views = [view("Ueberblick", width_cm * 0.95, -35.0, 35.0), view("Ueberblick flach", width_cm * 0.62, -12.0, 20.0)]
    for i, (row, _) in enumerate(entries):
        distance = min(max(show["size"](row) * 100.0 * 2.2, 1000.0), 60000.0)
        views.append(view(row["id"].replace("DA_Vehicle_", ""), distance, -18.0, 145.0, i))
    studio.set_editor_property("views", views)

    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden: " + show["map"])
    log("{}: {} angelegt, {} Modelle, {} Blicke".format(show["name"], show["map"], len(entries), len(views)))
    for i, (row, _) in enumerate(entries):
        log("  Blick {:2d}: {} ({:.1f} m)".format(i + 2, row["id"], show["size"](row)))


def main():
    rows = list(csv.DictReader(open(MODELS_CSV, encoding="utf-8")))
    for show in SHOWS:
        create_show(show, rows)


main()
