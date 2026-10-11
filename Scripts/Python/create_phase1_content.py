"""Legt die Phase-1-Inhalte von MilSim an (idempotent).

- Data Assets: Hierarchieebenen, Einheitendefinition, Organisations-Templates
- Testkarte /Game/MilSim/Maps/L_Phase1_Test mit Platzhalter-Boden, Licht, PlayerStart und zwei Spawnern

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase1_content.py" -unattended -nopause -nosplash
oder im Editor: Tools > Execute Python Script...

Bestehende Data Assets werden mit den Werten unten ueberschrieben.
Eine bestehende Karte wird NICHT veraendert (RECREATE_MAP = True setzt sie neu auf).
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
MAP_PATH = "/Game/MilSim/Maps/L_Phase1_Test"
SANDBOX_MAP_PATH = "/Game/MilSim/Maps/L_Phase2_Sandbox"
RECREATE_MAP = False

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def make_tags(names):
    container = unreal.GameplayTagContainer()
    for name in names:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(name))
        if result is not None:
            container = result
    return container


def get_or_create_data_asset(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        asset = eal.load_asset(path)
        log("Aktualisiere " + path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", cls)
        asset = asset_tools.create_asset(name, folder, cls, factory)
        log("Erzeuge " + path)
    if asset is None:
        raise RuntimeError("Asset konnte nicht angelegt werden: " + path)
    return asset


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_path_name())


# ---------------------------------------------------------------- Formationen
# (Asset-Name, Tag, Anzeigename, Form, seitlicher Abstand, Tiefenabstand) - Reihenfolge = Schnelltasten F1..
FORMATIONS = [
    ("DA_Formation_Line", "MilSim.Formation.Line", "Linie", "LINE", 400.0, 400.0),
    ("DA_Formation_Column", "MilSim.Formation.Column", "Kolonne", "COLUMN", 400.0, 400.0),
    ("DA_Formation_Wedge", "MilSim.Formation.Wedge", "Keil", "WEDGE", 400.0, 300.0),
    ("DA_Formation_Block", "MilSim.Formation.Block", "Block", "BLOCK", 350.0, 350.0),
]


def create_formations():
    folder = DATA_ROOT + "/Formations"
    for asset_name, tag, display, shape, spacing, depth in FORMATIONS:
        asset = get_or_create_data_asset(folder, asset_name, unreal.MilFormationDefinition)
        asset.set_editor_property("formation_tag", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        params = unreal.MilFormationParams()
        params.set_editor_property("shape", getattr(unreal.MilFormationShape, shape))
        params.set_editor_property("spacing", spacing)
        params.set_editor_property("depth_spacing", depth)
        asset.set_editor_property("params", params)
        save(asset)


# ---------------------------------------------------------------- Hierarchieebenen
# (Asset-Name, Tag, Anzeigename, Kurzname, Rang, erlaubte Unterebene, Standardformation)
ECHELONS = [
    ("DA_Echelon_Fireteam", "MilSim.Echelon.Fireteam", "Trupp", "Trp", 1, None, "MilSim.Formation.Wedge"),
    ("DA_Echelon_Squad", "MilSim.Echelon.Squad", "Gruppe", "Grp", 2, "MilSim.Echelon.Fireteam", "MilSim.Formation.Column"),
    ("DA_Echelon_Platoon", "MilSim.Echelon.Platoon", "Zug", "Zg", 3, "MilSim.Echelon.Squad", "MilSim.Formation.Line"),
    ("DA_Echelon_Company", "MilSim.Echelon.Company", "Kompanie", "Kp", 4, "MilSim.Echelon.Platoon", "MilSim.Formation.Line"),
    ("DA_Echelon_Battalion", "MilSim.Echelon.Battalion", "Bataillon", "Btl", 5, "MilSim.Echelon.Company", "MilSim.Formation.Line"),
    ("DA_Echelon_Brigade", "MilSim.Echelon.Brigade", "Brigade", "Brig", 6, "MilSim.Echelon.Battalion", "MilSim.Formation.Line"),
    ("DA_Echelon_Division", "MilSim.Echelon.Division", "Division", "Div", 7, "MilSim.Echelon.Brigade", "MilSim.Formation.Line"),
    ("DA_Echelon_Army", "MilSim.Echelon.Army", "Armee", "Armee", 8, "MilSim.Echelon.Division", "MilSim.Formation.Line"),
]


def create_echelons():
    folder = DATA_ROOT + "/Echelons"
    for asset_name, tag, display, short, rank, child, formation in ECHELONS:
        asset = get_or_create_data_asset(folder, asset_name, unreal.MilEchelonDefinition)
        asset.set_editor_property("echelon_tag", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("short_name", unreal.Text(short))
        asset.set_editor_property("rank", rank)
        asset.set_editor_property("allowed_child_echelons", make_tags([child] if child else []))
        asset.set_editor_property("default_formation", make_tag(formation))
        save(asset)


# ---------------------------------------------------------------- Waffen
def create_weapons():
    # PLATZHALTER-Werte, keine reale Waffe nachgebildet
    asset = get_or_create_data_asset(DATA_ROOT + "/Weapons", "DA_Weapon_Rifle", unreal.MilWeaponDefinition)
    asset.set_editor_property("display_name", unreal.Text("Sturmgewehr (Platzhalter)"))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag("MilSim.Ammo.Rifle"))
    stats.set_editor_property("effective_range", 30000.0)
    stats.set_editor_property("max_range", 60000.0)
    stats.set_editor_property("dispersion_degrees", 0.4)
    stats.set_editor_property("rounds_per_minute", 700.0)
    stats.set_editor_property("burst_length", 3)
    stats.set_editor_property("burst_pause_seconds", 0.6)
    stats.set_editor_property("damage", 35.0)
    stats.set_editor_property("magazine_capacity", 30)
    stats.set_editor_property("reload_seconds", 2.6)
    stats.set_editor_property("projectile_threshold_distance", 20000.0)
    stats.set_editor_property("muzzle_velocity", 90000.0)
    asset.set_editor_property("stats", stats)
    save(asset)
    return asset


# ---------------------------------------------------------------- Verbands-KI
def create_org_ai():
    asset = get_or_create_data_asset(DATA_ROOT + "/AI", "DA_OrgAI_Default", unreal.MilOrgAIDefinition)
    params = unreal.MilOrgAIParams()
    params.set_editor_property("engage_posture", make_tag("MilSim.Posture.Kneeling"))
    params.set_editor_property("withdraw_loss_fraction", 0.5)
    params.set_editor_property("withdraw_distance", 4000.0)
    params.set_editor_property("disengage_seconds", 8.0)
    params.set_editor_property("decision_interval", 1.0)
    asset.set_editor_property("params", params)
    save(asset)


# ---------------------------------------------------------------- Einheiten
def create_units(rifle):
    asset = get_or_create_data_asset(DATA_ROOT + "/Units", "DA_Unit_Rifleman", unreal.MilUnitDefinition)
    asset.set_editor_property("display_name", unreal.Text("Schuetze (Platzhalter)"))
    asset.set_editor_property("category_tags", make_tags(["MilSim.UnitCategory.Infantry"]))
    stats = unreal.MilUnitStats()
    stats.set_editor_property("move_speed", 150.0)
    stats.set_editor_property("fast_move_speed", 350.0)
    stats.set_editor_property("radius", 40.0)
    stats.set_editor_property("max_health", 100.0)
    stats.set_editor_property("wounded_below_fraction", 0.6)
    stats.set_editor_property("incapacitated_below_fraction", 0.15)
    # (Haltung, Geschwindigkeit, Hoehe cm, Streuung, Sichtbarkeit, Wechseldauer s) - PLATZHALTER-Werte
    postures = []
    for tag, speed, height, dispersion, visibility, transition in [
        ("MilSim.Posture.Standing", 1.0, 180.0, 1.0, 1.0, 0.8),
        ("MilSim.Posture.Kneeling", 0.5, 120.0, 0.7, 0.7, 0.6),
        ("MilSim.Posture.Prone", 0.15, 45.0, 0.45, 0.35, 1.2),
    ]:
        m = unreal.MilPostureModifiers()
        m.set_editor_property("posture", make_tag(tag))
        m.set_editor_property("speed_factor", speed)
        m.set_editor_property("height", height)
        m.set_editor_property("dispersion_factor", dispersion)
        m.set_editor_property("visibility_factor", visibility)
        m.set_editor_property("transition_seconds", transition)
        postures.append(m)
    stats.set_editor_property("postures", postures)
    asset.set_editor_property("stats", stats)
    asset.set_editor_property("primary_weapon", rifle)
    asset.set_editor_property("magazine_count", 7)
    asset.set_editor_property("default_posture", make_tag("MilSim.Posture.Standing"))
    save(asset)
    return asset


# ---------------------------------------------------------------- Organisations-Templates
def unit_slot(unit, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def child(template, count):
    entry = unreal.MilOrgTemplateChild()
    entry.set_editor_property("template", template)
    entry.set_editor_property("count", count)
    return entry


def create_template(name, echelon, display, units, children):
    asset = get_or_create_data_asset(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", make_tag(echelon))
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("units", units)
    asset.set_editor_property("children", children)
    save(asset)
    return asset


def create_templates(rifleman):
    leader, rifle = "MilSim.Role.Leader", "MilSim.Role.Rifleman"
    fireteam = create_template("DA_Org_Fireteam", "MilSim.Echelon.Fireteam", "Trupp",
                               [unit_slot(rifleman, leader, 1, True), unit_slot(rifleman, rifle, 3, False)], [])
    squad = create_template("DA_Org_Squad", "MilSim.Echelon.Squad", "Gruppe",
                            [unit_slot(rifleman, leader, 1, True)], [child(fireteam, 2)])
    platoon = create_template("DA_Org_Platoon", "MilSim.Echelon.Platoon", "Zug",
                              [unit_slot(rifleman, leader, 1, True)], [child(squad, 3)])
    return squad, platoon


# ---------------------------------------------------------------- Testkarte
def spawn(eas, cls, label, location, yaw=0.0):
    actor = eas.spawn_actor_from_class(cls, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if actor is None:
        raise RuntimeError("Actor konnte nicht erzeugt werden: " + label)
    actor.set_actor_label(label)
    return actor


def create_map(squad, platoon):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if eal.does_asset_exist(MAP_PATH) and not RECREATE_MAP:
        log("Karte existiert bereits, wird nicht veraendert: " + MAP_PATH)
        return
    if eal.does_asset_exist(MAP_PATH):
        eal.delete_asset(MAP_PATH)

    if not les.new_level(MAP_PATH):
        raise RuntimeError("Karte konnte nicht angelegt werden: " + MAP_PATH)

    # PLATZHALTER-Boden: 400 m x 400 m
    floor = spawn(eas, unreal.StaticMeshActor, "Floor_Placeholder", unreal.Vector(0, 0, 0))
    floor.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Plane"))
    floor.static_mesh_component.set_material(0, eal.load_asset("/Engine/EngineMaterials/WorldGridMaterial"))
    floor.set_actor_scale3d(unreal.Vector(400.0, 400.0, 1.0))

    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000),
                                     unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    spawn(eas, unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(eas, unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 500))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:  # nur Optik
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))

    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-4000, 0, 1500))

    blue = spawn(eas, unreal.MilScenarioSpawner, "Spawner_Blue_Platoon", unreal.Vector(-1500, 0, 0), 0.0)
    blue.set_editor_property("template", platoon)
    blue.set_editor_property("faction", make_tag("MilSim.Faction.Blue"))

    red = spawn(eas, unreal.MilScenarioSpawner, "Spawner_Red_Squad", unreal.Vector(3000, 0, 0), 180.0)
    red.set_editor_property("template", squad)
    red.set_editor_property("faction", make_tag("MilSim.Faction.Red"))

    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden.")
    log("Karte angelegt: " + MAP_PATH)


NAV_BOUNDS_CENTER = unreal.Vector(0, 0, 0)
NAV_BOUNDS_SIZE = unreal.Vector(20000, 20000, 2000)  # 200 m x 200 m x 20 m


def ensure_nav_bounds(map_path=MAP_PATH, size=None):
    """Ergaenzt ein NavMeshBoundsVolume in der Karte, falls keines vorhanden ist (auch bei bestehender Karte)."""
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(map_path):
        raise RuntimeError("Karte konnte nicht geladen werden: " + map_path)

    existing = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume)]
    if existing:
        log("NavMeshBoundsVolume bereits vorhanden.")
        build_and_save_navigation(les, map_path)
        return

    volume = unreal.MilSimEditorLibrary.create_nav_mesh_bounds_volume(NAV_BOUNDS_CENTER, size or NAV_BOUNDS_SIZE)
    if volume is None:
        raise RuntimeError("NavMeshBoundsVolume konnte nicht angelegt werden.")
    origin, extent = volume.get_actor_bounds(False)
    if extent.x < 1000 or extent.y < 1000:
        raise RuntimeError("NavMeshBoundsVolume hat keine gueltige Ausdehnung: {}".format(extent))
    log("NavMeshBoundsVolume angelegt, Ausdehnung {}".format(extent))
    build_and_save_navigation(les, map_path)


def build_and_save_navigation(les, map_path):
    # Navigationsdaten in der Karte speichern: PIE-Welten bekommen so immer einen RecastNavMesh-Actor,
    # unabhaengig davon, welche Karte der Editor beim Start geladen hat. Zur Laufzeit wird dynamisch aktualisiert.
    if not unreal.MilSimEditorLibrary.build_navigation():
        raise RuntimeError("Navigation konnte nicht gebaut werden: " + map_path)
    if not les.save_current_level():
        raise RuntimeError("Karte konnte nicht gespeichert werden: " + map_path)
    log("Navigation gebaut und gespeichert: " + map_path)


# ---------------------------------------------------------------- Phase-2-Sandbox (PLATZHALTER-Geometrie)
def spawn_box(eas, label, center, size_cm, material=None):
    """Quader aus /Engine/BasicShapes/Cube (100 cm) mit gegebener Groesse; Mittelpunkt in center."""
    actor = spawn(eas, unreal.StaticMeshActor, label, unreal.Vector(center[0], center[1], center[2]))
    actor.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube"))
    if material:
        actor.static_mesh_component.set_material(0, material)
    actor.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return actor


def create_sandbox_map(squad, platoon):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(SANDBOX_MAP_PATH) and not RECREATE_MAP:
        log("Sandbox existiert bereits, wird nicht veraendert: " + SANDBOX_MAP_PATH)
        return
    if eal.does_asset_exist(SANDBOX_MAP_PATH):
        eal.delete_asset(SANDBOX_MAP_PATH)
    if not les.new_level(SANDBOX_MAP_PATH):
        raise RuntimeError("Sandbox konnte nicht angelegt werden")

    # Boden 300 m x 300 m
    floor = spawn(eas, unreal.StaticMeshActor, "Floor_Placeholder", unreal.Vector(0, 0, 0))
    floor.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Plane"))
    floor.static_mesh_component.set_material(0, eal.load_asset("/Engine/EngineMaterials/WorldGridMaterial"))
    floor.set_actor_scale3d(unreal.Vector(300.0, 300.0, 1.0))

    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    spawn(eas, unreal.SkyAtmosphere, "SkyAtmosphere", unreal.Vector(0, 0, 0))
    sky = spawn(eas, unreal.SkyLight, "SkyLight", unreal.Vector(0, 0, 500))
    try:
        sky.light_component.set_editor_property("real_time_capture", True)
    except Exception as exc:
        unreal.log_warning("[MilSim] SkyLight real_time_capture nicht gesetzt: {}".format(exc))
    spawn(eas, unreal.PlayerStart, "PlayerStart", unreal.Vector(-10000, 0, 1500))

    # Gebaeudeblock zwischen den Seiten (verdeckt die Sicht), 15 x 40 x 6 m
    spawn_box(eas, "Cover_Building", (4500, 0, 300), (1500, 4000, 600))
    # Lange Mauer im Norden, 30 m x 0,5 m x 2,5 m
    spawn_box(eas, "Cover_LongWall", (1500, 6000, 125), (3000, 50, 250))
    # Niedrige Mauern (1 m, Deckung fuer Knien/Liegen)
    for i, y in enumerate((-3000, 0, 3000)):
        spawn_box(eas, "Cover_LowWall_{}".format(i), (-1500, y, 50), (40, 800, 100))
    # Kisten
    for i, (x, y) in enumerate(((1500, -2000), (1500, 2000), (-4000, 1500), (2500, -500))):
        spawn_box(eas, "Cover_Crate_{}".format(i), (x, y, 60), (150, 150, 120))

    blue = spawn(eas, unreal.MilScenarioSpawner, "Spawner_Blue_Platoon", unreal.Vector(-7000, 0, 0), 0.0)
    blue.set_editor_property("template", platoon)
    blue.set_editor_property("faction", make_tag("MilSim.Faction.Blue"))
    red = spawn(eas, unreal.MilScenarioSpawner, "Spawner_Red_Squad", unreal.Vector(7000, 0, 0), 180.0)
    red.set_editor_property("template", squad)
    red.set_editor_property("faction", make_tag("MilSim.Faction.Red"))

    if not les.save_current_level():
        raise RuntimeError("Sandbox konnte nicht gespeichert werden.")
    log("Sandbox angelegt: " + SANDBOX_MAP_PATH)


def main():
    create_formations()
    create_echelons()
    create_org_ai()
    rifle = create_weapons()
    rifleman = create_units(rifle)
    squad, platoon = create_templates(rifleman)
    create_map(squad, platoon)
    ensure_nav_bounds()
    create_sandbox_map(squad, platoon)
    ensure_nav_bounds(SANDBOX_MAP_PATH, unreal.Vector(30000, 30000, 2000))
    log("Fertig.")


main()
