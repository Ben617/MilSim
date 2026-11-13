"""Kapitel W (W-M4): Hand gebaute Karte DA_World_Valley und L_World_Valley mit den Weltbau-Werkzeugen.

Dieses Skript ist zugleich das Beispiel fuer den Weltbau von Hand: Es benutzt ausschliesslich die Werkzeuge der
Weltbeschreibung (`unreal.MilWorldDescription`) und die Editor-Werkzeuge (`unreal.MilWorldEditorLibrary`) - also genau
das, was spaeter hinter den Editor-Knoepfen bzw. dem Karteneditor im Menue (W-M9) steckt:

  init_grid / add_hill / smooth_area      Gelaende formen
  add_river                               Flussbett schneiden und Wasser malen
  add_road                                Strasse zeichnen (planiert die Trasse)
  place_settlement / add_structure        Ortschaft und einzelne Bauwerke setzen
  paint_surface_rect / _circle / _line    Flaechen malen (Wald, Schlamm, Hecken)
  set_zone                                Aufstellungsraeume und Ziele
  check_world                             Pruefen (Raeume erreichbar, nichts im Wasser, nichts ausserhalb)
  MilWorldEditorLibrary.create_preview    Vorschaubild
  MilWorldEditorLibrary.create_map_for_world  spielbare Karte anlegen

Die Karte: Tal 2,4 x 1,8 km mit Bach von Nord nach Sued, Strassenbruecke, Dorf am Westufer, Hoehe im Osten,
Waldstueck im Norden, Aufstellungsraeume West und Ost, Ziele Dorf und Hoehe.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_world_handmade.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
WORLD_PATH = DATA_ROOT + "/Worlds"
MAP_PATH = "/Game/MilSim/Maps/L_World_Valley"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

SIZE_X, SIZE_Y = 2400.0, 1800.0  # m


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


def v2(x_m, y_m):
    return unreal.Vector2D(x_m * 100.0, y_m * 100.0)


def build_world():
    world = get_or_create(WORLD_PATH, "DA_World_Valley", unreal.MilWorldDescription)
    world.set_editor_property("display_name", unreal.Text("Tal mit Dorf (hand gebaut)"))
    world.set_editor_property("center", unreal.Vector2D(0.0, 0.0))
    world.set_editor_property("roads", [])
    world.set_editor_property("structures", [])
    world.clear_zones()

    # 1. Gelaende: Raster, Talsohle in der Mitte, Hoehen an den Raendern
    world.init_grid(SIZE_X, SIZE_Y, 8.0, 16.0, make_tag("MilSim.Surface.Terrain"))
    world.add_hill(v2(0, 0), SIZE_X * 100.0, 800.0)            # sanfte Grundwoelbung
    world.add_hill(v2(-900, 300), 40000.0, 5500.0)             # Hoehe West
    world.add_hill(v2(850, -150), 50000.0, 7000.0)             # Hoehe Ost (Ziel)
    world.add_hill(v2(600, 600), 30000.0, 3500.0)
    world.smooth_area(v2(0, 0), SIZE_X * 100.0, 1)

    # Schlamm in der Niederung VOR dem Bach malen (2026-11-13): danach gemalt, ueberschrieb er den Bach auf ~3 km -
    # dort war der Bach fuer die Simulation Schlamm (durchwatbar) und hatte keine Wasserflaeche
    world.paint_surface_rect(make_tag("MilSim.Surface.Mud"), v2(-100, -650), v2(250, 120))

    # 2. Bach von Nord nach Sued (12 m breit, 2,5 m tief) - schneidet das Bett und malt Wasser
    river = [v2(-120, 880), v2(-60, 400), v2(-20, 0), v2(-80, -400), v2(-40, -880)]
    changed = world.add_river(river, 1200.0, 250.0)
    log("Bach: {} Stuetzstellen abgesenkt".format(changed))

    # 3. Strassen (planieren die Trasse): Landstrasse West-Ost ueber die Bruecke, Feldweg zum Dorf
    world.add_road([v2(-1150, 60), v2(-400, 40), v2(-20, 0), v2(400, -60), v2(1150, -40)], 1, 700.0, True)
    world.add_road([v2(-400, 40), v2(-500, 300), v2(-560, 520)], 3, 400.0, True)

    # 4. Bruecke ueber den Bach und eine Furt weiter suedlich
    world.add_structure(load(DATA_ROOT + "/Structures/DA_Terrain_Bridge"), v2(-20, 0), 0.0)
    world.add_structure(load(DATA_ROOT + "/Structures/DA_Terrain_Ford"), v2(-60, -400), 0.0)

    # 5. Dorf am Westufer aus Ortschaftsbausteinen (ebnet den Bauplatz ein)
    placed = 0
    for block, x, y, yaw in [("DA_Settlement_Square", -560, 520, 0.0), ("DA_Settlement_Street", -480, 380, 90.0),
                             ("DA_Settlement_Farm", -760, 240, 0.0)]:
        placed += world.place_settlement(load(DATA_ROOT + "/Settlements/" + block), v2(x, y), yaw, True)
    log("Dorf: {} Bauwerke gesetzt".format(placed))

    # 6. Flaechen malen: Wald im Norden, Hecken an den Feldgrenzen (Schlamm s. oben, vor dem Bach)
    world.paint_surface_rect(make_tag("MilSim.Surface.Forest"), v2(400, 650), v2(300, 180))
    world.paint_surface_circle(make_tag("MilSim.Surface.Forest"), v2(-850, -500), 20000.0)
    world.paint_surface_line(make_tag("MilSim.Surface.Forest"), [v2(200, -300), v2(700, -320), v2(900, -500)], 3000.0)

    # 7. Aufstellungsraeume und Ziele
    world.set_zone(0, v2(-1050, 0), v2(120, 400), unreal.Text("Aufstellungsraum West"))
    world.set_zone(1, v2(1050, 0), v2(120, 400), unreal.Text("Aufstellungsraum Ost"))
    world.set_zone(-1, v2(-560, 480), v2(150, 150), unreal.Text("Ziel: Dorf"))
    world.set_zone(-1, v2(850, -150), v2(120, 120), unreal.Text("Ziel: Hoehe Ost"))

    # 8. Pruefen
    problems = world.check_world()
    for problem in problems:
        unreal.log_warning("[MilSim] Pruefung: " + problem)
    if problems:
        raise RuntimeError("Weltbeschreibung hat {} Beanstandungen (siehe Log)".format(len(problems)))
    log("Pruefung ohne Beanstandung")

    # 9. Speichern, Vorschaubild, Karte
    if not unreal.MilWorldEditorLibrary.save_world(world):
        raise RuntimeError("Weltbeschreibung konnte nicht gespeichert werden")
    if unreal.MilWorldEditorLibrary.create_preview(world, 512) is None:
        raise RuntimeError("Vorschaubild konnte nicht erzeugt werden")
    if not unreal.MilWorldEditorLibrary.create_map_for_world(world, MAP_PATH, True):
        raise RuntimeError("Karte konnte nicht angelegt werden")
    log("Kapitel W: Hand gebaute Karte angelegt (W-M4)")


build_world()
