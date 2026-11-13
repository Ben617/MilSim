"""Kapitel W (W-M5): generierte Karte DA_World_Generated und L_World_Generated.

Vollstaendige Weltgenerierung: Relief und Wasser (W-M5), Siedlungen und Strassennetz (W-M6), Landnutzung und
Spielinformation (W-M7) - alles aus Startwert und Parametern, ohne Handarbeit.

  4 x 4 km Huegelland, Startwert 20261023, Hoehenraster 8 m, Flaechenkarte 16 m
  Erosion mit 20 000 Tropfen je Quadratkilometer, Fluesse ab 2 % Einzugsgebiet, Furten alle 1,5 km

Gleicher Startwert = gleiche Karte (auch zur Laufzeit im Menue, W-M8).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_world_generated.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
WORLD_PATH = DATA_ROOT + "/Worlds"
MAP_PATH = "/Game/MilSim/Maps/L_World_Generated"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

SEED = 20261023
SIZE_X, SIZE_Y = 4000.0, 4000.0  # m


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


def v2(x_m, y_m):
    return unreal.Vector2D(x_m * 100.0, y_m * 100.0)


def main():
    world = get_or_create(WORLD_PATH, "DA_World_Generated", unreal.MilWorldDescription)
    world.set_editor_property("display_name", unreal.Text(""))   # der Generator vergibt den Namen (W-M7)
    world.set_editor_property("center", unreal.Vector2D(0.0, 0.0))
    world.set_editor_property("roads", [])
    world.set_editor_property("structures", [])
    world.clear_zones()

    params = unreal.MilWorldGenParams()
    params.set_editor_property("seed", SEED)
    params.set_editor_property("size_meters_x", SIZE_X)
    params.set_editor_property("size_meters_y", SIZE_Y)
    params.set_editor_property("cell_size_meters", 8.0)
    params.set_editor_property("surface_cell_size_meters", 16.0)
    params.set_editor_property("terrain_kind", unreal.MilTerrainKind.HILLS)
    params.set_editor_property("droplets_per_sq_km", 20000)
    params.set_editor_property("river_threshold", 0.02)
    params.set_editor_property("ford_spacing_meters", 1500.0)
    params.set_editor_property("ford_definition", load(DATA_ROOT + "/Structures/DA_Terrain_Ford"))

    # W-M7: Landnutzung und Spielinformation
    params.set_editor_property("forest_fraction", 0.28)
    params.set_editor_property("forest_patch_meters", 450.0)
    params.set_editor_property("field_radius_meters", 800.0)
    params.set_editor_property("field_parcel_meters", 200.0)
    params.set_editor_property("hedge_definition", load(DATA_ROOT + "/Structures/DA_Terrain_Hedge"))
    params.set_editor_property("marsh_width_meters", 40.0)
    params.set_editor_property("objective_count", 3)
    params.set_editor_property("deployment_depth_meters", 350.0)

    report = unreal.MilWorldGenerator.generate_relief_and_water(world, params)
    log("Generator: {:.0f} bis {:.0f} m Hoehe, {} Flusszellen, {} Seezellen, {} Furten, {} gefuellte Senken, {:.0f} ms".format(
        report.get_editor_property("min_height_meters"), report.get_editor_property("max_height_meters"),
        report.get_editor_property("river_cells"), report.get_editor_property("lake_cells"),
        report.get_editor_property("fords"), report.get_editor_property("filled_sinks"),
        report.get_editor_property("seconds") * 1000.0))

    # W-M6: Siedlungen und Strassennetz
    params.set_editor_property("settlement_blocks", [
        load(DATA_ROOT + "/Settlements/DA_Settlement_Village"),
        load(DATA_ROOT + "/Settlements/DA_Settlement_Farm"),
        load(DATA_ROOT + "/Settlements/DA_Settlement_Square"),
        load(DATA_ROOT + "/Settlements/DA_Settlement_Street"),
    ])
    # Kapitel OG: Ortsgenerator - Orte aus einem Strassenplan statt aus Bausteinen (Liste wie in DefaultGame.ini)
    town = []
    for name, zones, weight, role in [("House", 7, 3.0, "HOUSE"), ("Rowhouse", 3, 3.0, "HOUSE"), ("Apartment", 1, 1.5, "HOUSE"),
                                      ("Plattenbau", 1, 0.4, "HOUSE"), ("Church", 7, 1.0, "CHURCH"), ("School", 2, 1.0, "SCHOOL"),
                                      ("FuelStation", 6, 1.0, "FUEL"), ("Industry", 6, 1.0, "INDUSTRY"), ("Warehouse", 6, 1.0, "INDUSTRY"),
                                      ("Farmhouse", 4, 2.0, "FARM"), ("Barn", 4, 1.5, "FARM"), ("Silo", 4, 0.4, "FARM"),
                                      ("Greenhouse", 4, 0.4, "FARM")]:
        entry = unreal.MilTownBuilding()
        entry.set_editor_property("definition", load(DATA_ROOT + "/Structures/DA_Building_" + name))
        entry.set_editor_property("zones", zones)
        entry.set_editor_property("weight", weight)
        entry.set_editor_property("role", getattr(unreal.MilTownRole, role))
        town.append(entry)
    params.set_editor_property("town_buildings", town)
    params.set_editor_property("settlements_per_sq_km", 0.4)
    params.set_editor_property("min_settlement_spacing_meters", 900.0)
    params.set_editor_property("bridge_definition", load(DATA_ROOT + "/Structures/DA_Terrain_Bridge"))
    # Kapitel BR: Brueckenarten nach Spannweite (create_bridges_content.py)
    params.set_editor_property("bridge_definitions", [load(DATA_ROOT + "/Structures/DA_Terrain_" + n)
                                                      for n in ("BridgeShort", "Bridge", "BridgeLong", "BridgeRiver")])
    params.set_editor_property("road_cell_size_meters", 80.0)
    towns = unreal.MilWorldGenerator.generate_settlements_and_roads(world, params)
    log("Siedlungen: {} Orte, {} Gebaeude, {} Strassen ({:.1f} km), {} Bruecken, {:.0f} ms".format(
        towns.get_editor_property("settlements"), towns.get_editor_property("buildings"),
        towns.get_editor_property("roads"), towns.get_editor_property("road_kilometers"),
        towns.get_editor_property("bridges"), towns.get_editor_property("seconds") * 1000.0))

    land = unreal.MilWorldGenerator.generate_land_use_and_zones(world, params)
    log("Landnutzung: {} Waldzellen, {} Parzellen, {} Hecken, {} Sumpfzellen, {} Schneezellen, {} Ziele, {:.0f} ms".format(
        land.get_editor_property("forest_cells"), land.get_editor_property("field_parcels"),
        land.get_editor_property("hedges"), land.get_editor_property("marsh_cells"),
        land.get_editor_property("snow_cells"), land.get_editor_property("objectives"),
        land.get_editor_property("seconds") * 1000.0))

    problems = world.check_world()
    for problem in problems:
        unreal.log_warning("[MilSim] Pruefung: " + problem)
    log("Pruefung: {} Beanstandungen".format(len(problems)))

    if not unreal.MilWorldEditorLibrary.save_world(world):
        raise RuntimeError("Weltbeschreibung konnte nicht gespeichert werden")
    if unreal.MilWorldEditorLibrary.create_preview(world, 512) is None:
        raise RuntimeError("Vorschaubild konnte nicht erzeugt werden")
    if not unreal.MilWorldEditorLibrary.create_map_for_world(world, MAP_PATH, True):
        raise RuntimeError("Karte konnte nicht angelegt werden")
    log("Kapitel W: generierte Karte angelegt (W-M5)")


main()
