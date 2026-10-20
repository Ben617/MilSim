"""Legt die Inhalte des Kapitels F1 Menue "Gefechtsaufstellung" an (idempotent, PLATZHALTER, docs/CONCEPT_MENU.md).

F1-M2: Karteninfos (UMilMapInfo, /Game/MilSim/Data/Maps/DA_Map_*) mit Aufstellungsraeumen je Seite fuer die vorhandenen Karten und die
Menuekarte L_MainMenu (leer, Spielmodus AMilMenuGameMode). Die Reihenfolge der Kartenwahl steht in DefaultGame.ini (MenuMaps).

Voraussetzung: die Karten der Kapitel (create_*_map.py) und create_organizations_content.py (Kraeftekatalog).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_menu_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
FOLDER = DATA_ROOT + "/Maps"
MENU_MAP = "/Game/MilSim/Maps/L_MainMenu"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def get_or_create(name, cls):
    path = "{}/{}".format(FOLDER, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, FOLDER, cls, factory)


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def zone(name, side, center_m, half_m, facing):
    z = unreal.MilDeploymentZone()
    z.set_editor_property("name", name)
    z.set_editor_property("side", side)
    z.set_editor_property("center", unreal.Vector2D(center_m[0] * 100.0, center_m[1] * 100.0))
    z.set_editor_property("half_extent", unreal.Vector2D(half_m[0] * 100.0, half_m[1] * 100.0))
    z.set_editor_property("facing_yaw", facing)
    return z


# (Asset, Karte, Name, Beschreibung, Groesse m, Raeume [(Name, Seite, Mitte m, halbe Ausdehnung m (Tiefe, Breite), Blickrichtung)])
# Die Raeume liegen so weit auseinander, wie es die Karte zulaesst: aufgestellt wird am HINTEREN Rand des Raums (Abstand zum Gegner),
# nach vorn fuellt sich der Raum erst bei vielen Verbaenden. Tiefe/Breite nach den Gefechtsbreiten (docs/CONCEPT_WORLD.md §10).
MAPS = [
    ("DA_Map_Sandbox", "/Game/MilSim/Maps/L_Phase2_Sandbox", "Sandbox (klein, 300 m)", "Offenes Gelaende 300 x 300 m - fuer Zug- und Kompaniegefechte auf kurze Entfernung (rund 280 m Abstand).",
     (300, 300), [("West", 0, (-95, 0), (50, 130), 0.0), ("Ost", 1, (95, 0), (50, 130), 180.0)]),
    ("DA_Map_Land", "/Game/MilSim/Maps/L_Land_Test", "Landstreitkraefte (2 km)", "2 x 1,5 km mit Fluss, Bruecken und Schnee - Bataillon gegen Bataillon, rund 1,9 km Abstand beim Start.",
     (2000, 1500), [("West", 0, (-700, 0), (250, 650), 0.0), ("Ost", 1, (700, 0), (250, 650), 180.0)]),
    ("DA_Map_Command", "/Game/MilSim/Maps/L_Command_Test", "Kommandostrukturen (2 km)", "2 x 1,5 km mit Steuerungsmitteln - Bataillon gegen Bataillon, rund 1,9 km Abstand beim Start.",
     (2000, 1500), [("West", 0, (-700, 0), (250, 650), 0.0), ("Ost", 1, (700, 0), (250, 650), 180.0)]),
    ("DA_Map_Settlement", "/Game/MilSim/Maps/L_Settlement_Test", "Ortschaft (1,2 km)", "1,2 x 0,8 km: Fluss mit Bruecken, Dorf aus Bausteinen - Angriff auf das Dorf (Rot verteidigt), rund 900 m Anmarsch.",
     (1200, 800), [("West", 0, (-420, 0), (150, 330), 0.0), ("Dorf", 1, (170, 0), (150, 280), 180.0)]),
    ("DA_Map_Structures2", "/Game/MilSim/Maps/L_Structures2_Test", "Ortschaft 2 (Strassennetz)", "1,2 x 0,8 km: Strassennetz, Furt und Bruecke, Marktplatz, Plattenbau, Bahnhof - begehbare Gebaeude und Brand, rund 900 m Anmarsch.",
     (1200, 800), [("West", 0, (-420, 0), (150, 330), 0.0), ("Ortschaft", 1, (150, 0), (150, 280), 180.0)]),
    ("DA_Map_Test", "/Game/MilSim/Maps/L_Phase1_Test", "Testgelaende (sehr klein, 200 m)", "200 x 200 m - nur zum Ausprobieren mit Gruppen und Zuegen; der Abstand reicht nur fuer rund 190 m.",
     (200, 200), [("West", 0, (-65, 0), (30, 75), 0.0), ("Ost", 1, (65, 0), (30, 75), 180.0)]),
]


def create_map_infos():
    for name, package, display, description, size, zones in MAPS:
        info = get_or_create(name, unreal.MilMapInfo)
        info.set_editor_property("map_package", package)
        info.set_editor_property("display_name", unreal.Text(display))
        info.set_editor_property("description", unreal.Text(description))
        info.set_editor_property("size_meters", unreal.Vector2D(size[0], size[1]))
        info.set_editor_property("zones", [zone(*z) for z in zones])
        info.set_editor_property("suppress_map_spawners", True)
        save(info)
        log("Karteninfo {} ({} Raeume)".format(display, len(zones)))


def create_menu_map():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(MENU_MAP):
        log("Menuekarte existiert bereits, wird neu angelegt: " + MENU_MAP)
        eal.delete_asset(MENU_MAP)
    if not les.new_level(MENU_MAP):
        raise RuntimeError("Menuekarte konnte nicht angelegt werden")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    settings = world.get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.MilMenuGameMode.static_class())
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.set_actor_label("Sun")
    if not les.save_current_level():
        raise RuntimeError("Menuekarte konnte nicht gespeichert werden")
    log("Menuekarte angelegt: " + MENU_MAP)


create_map_infos()
create_menu_map()
