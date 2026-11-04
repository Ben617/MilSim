"""Legt die Inhalte des Kapitels H2 Strukturen an (idempotent, PLATZHALTER-Werte, docs/CONCEPT_STRUCTURES2.md).

H2-M2: Furt (DA_Terrain_Ford) - Wasser im Grundriss fuer Infanterie und Landfahrzeuge passierbar (langsam).
H2-M3: Gebaeudegenerator - Vorgaben (Raumgroesse, Halle, Fenster, Innen-/Dachplaetze) fuer die zehn vorhandenen Gebaeudetypen; ihre Plaetze
       bleiben wie von create_structures_content.py erzeugt.
H2-M6: Brand - Entzuendlichkeit je Gebaeude- bzw. Gelaendetyp (Holz hoch, Beton niedrig).
H2-M7: neue Typen - Gebaeude aus dem Generator (Schule, Bahnhof, Plattenbau, Kirchturm, Schutzraum, Hangar, Silo, Gewaechshaus, Ruine) und
       Gelaende/Infrastruktur (Bahndamm, Graben, Boeschung, Masten, Allee, Stein-/Holzhaufen, Wrack, Kontrollpunkt).
H2-M8: Ortschaftsbausteine 2.0 - Platz, Plattenbausiedlung, Bahnhof, Ortseingang (Strassenstreifen werden zur Laufzeit zu Strassen des
       Strassennetzes, AMilRoadActor).

Voraussetzung: create_structures_content.py (DA_Terrain_Bridge).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_structures2_content.py" -unattended -nopause -nosplash
"""

import math
import os

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary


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


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# ---------------------------------------------------------------- H2-M2 Gewaesser

def create_ford():
    path = DATA_ROOT + "/Structures/DA_Terrain_Ford"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Structures/DA_Terrain_Bridge", path)
    ford = load(path)
    ford.set_editor_property("structure_type", make_tag("MilSim.Structure.Ford"))
    ford.set_editor_property("display_name", unreal.Text("Furt"))
    ford.set_editor_property("half_extent", unreal.Vector2D(1200.0, 400.0))
    ford.set_editor_property("height", 10.0)
    ford.set_editor_property("bridge_load_tons", 0.0)
    ford.set_editor_property("ford", True)
    ford.set_editor_property("vehicle_speed_factor", 0.4)
    ford.set_editor_property("concealment_factor", 1.0)
    ford.set_editor_property("slots", [])
    ford.set_editor_property("max_health", 1000000.0)  # nicht zerstoerbar (Gelaende)
    ford.set_editor_property("placeholder_color", unreal.LinearColor(0.35, 0.45, 0.5, 1.0))
    save(ford)
    log("Furt angelegt")


# ---------------------------------------------------------------- H2-M3 Gebaeudegenerator

# (Asset, Raumgroesse m, Halle, maximale Fenster je Geschoss, Innenplaetze je Geschoss, Dachplaetze) - wie BUILDINGS in create_structures_content.py
BUILDING_PRESETS = [
    ("DA_Building_House", 4.0, False, 8, 2, 2),
    ("DA_Building_Rowhouse", 3.0, False, 4, 1, 1),
    ("DA_Building_Apartment", 5.0, False, 12, 3, 4),
    ("DA_Building_Highrise", 6.0, False, 8, 2, 4),
    ("DA_Building_Warehouse", 8.0, True, 10, 6, 0),
    ("DA_Building_Farmhouse", 4.0, False, 8, 2, 2),
    ("DA_Building_Barn", 6.0, True, 6, 4, 0),
    ("DA_Building_Church", 6.0, True, 8, 6, 2),
    ("DA_Building_Industry", 10.0, False, 12, 6, 4),
    ("DA_Building_FuelStation", 4.0, False, 4, 2, 0),
]


def building_params(room, open_plan, windows, interior, roof):
    p = unreal.MilBuildingParams()
    p.set_editor_property("room_size", room * 100.0)
    p.set_editor_property("open_plan", open_plan)
    p.set_editor_property("window_spacing", 400.0)
    p.set_editor_property("max_windows_per_floor", windows)
    p.set_editor_property("interior_per_floor", interior)
    p.set_editor_property("roof_slots", roof)
    return p


def create_building_presets():
    for name, room, open_plan, windows, interior, roof in BUILDING_PRESETS:
        asset = load(DATA_ROOT + "/Structures/" + name)
        asset.set_editor_property("generator", building_params(room, open_plan, windows, interior, roof))
        save(asset)
        log("Generator-Vorgabe {}".format(name))


# ---------------------------------------------------------------- H2-M6 Brand

FLAMMABILITY = {
    "DA_Building_House": 0.25, "DA_Building_Rowhouse": 0.25, "DA_Building_Apartment": 0.08, "DA_Building_Highrise": 0.03,
    "DA_Building_Warehouse": 0.2, "DA_Building_Farmhouse": 0.35, "DA_Building_Barn": 0.7, "DA_Building_Church": 0.1,
    "DA_Building_Industry": 0.1, "DA_Building_FuelStation": 0.6, "DA_Terrain_Woods": 0.3, "DA_Terrain_Hedge": 0.2,
}


def set_flammability():
    for name, value in FLAMMABILITY.items():
        asset = load(DATA_ROOT + "/Structures/" + name)
        asset.set_editor_property("flammability", value)
        save(asset)
        log("Entzuendlichkeit {}: {}".format(name, value))


# ---------------------------------------------------------------- H2-M7 neue Typen

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = DATA_ROOT + "/Structures"
# Schadensfaktor je Bedrohung (Gewehr, Splitter, Steilfeuer, Panzerabwehr) - wie MATERIALS in create_structures_content.py
MATERIALS = {
    "brick": (0.35, 0.3, 0.6, 0.8), "concrete": (0.2, 0.2, 0.4, 0.6), "sheet": (0.8, 0.6, 1.0, 1.0), "wood": (0.7, 0.5, 0.9, 1.0),
    "glass": (1.0, 1.0, 1.0, 1.0), "bunker": (0.05, 0.05, 0.15, 0.4),
}


def get_or_create(name, cls):
    path = "{}/{}".format(FOLDER, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, FOLDER, cls, factory)


def protection(values):
    p = unreal.MilStructureProtection()
    p.set_editor_property("rifle", values[0])
    p.set_editor_property("fragment", values[1])
    p.set_editor_property("indirect", values[2])
    p.set_editor_property("anti_tank", values[3])
    return p


def slot(x, y, yaw, floor, kind):
    s = unreal.MilStructureSlot()
    s.set_editor_property("offset", unreal.Vector2D(x, y))
    s.set_editor_property("yaw", yaw)
    s.set_editor_property("floor", floor)
    s.set_editor_property("kind", kind)
    return s


# (Asset, Tag, Name, halbe Ausdehnung X/Y m, Geschosse, Geschosshoehe m, Material, Lebenspunkte, Einsturzanteil, Eingaenge (x, y) m,
#  Raumgroesse m, Halle, Fenster je Geschoss, Innen je Geschoss, Dachplaetze, Entzuendlichkeit, Anfangszustand, Farbe)
NEW_BUILDINGS = [
    ("DA_Building_School", "MilSim.Structure.School", "Schule/Rathaus", (20.0, 10.0), 3, 3.5, "brick", 6000.0, 0.6, [(-20.0, 0.0), (0.0, 10.0)], 6.0, False, 14, 4, 4, 0.15, 1.0, None),
    ("DA_Building_Station", "MilSim.Structure.Station", "Bahnhof", (15.0, 7.5), 2, 4.0, "brick", 4000.0, 0.5, [(-15.0, 0.0), (15.0, 0.0), (0.0, -7.5)], 5.0, False, 12, 4, 2, 0.15, 1.0, None),
    ("DA_Building_Plattenbau", "MilSim.Structure.Plattenbau", "Plattenbau (6 Geschosse)", (25.0, 6.0), 6, 2.8, "concrete", 14000.0, 0.8, [(-25.0, 0.0), (0.0, -6.0)], 5.0, False, 14, 3, 4, 0.05, 1.0, None),
    ("DA_Building_ChurchTower", "MilSim.Structure.ChurchTower", "Kirchturm", (3.0, 3.0), 6, 4.0, "concrete", 4000.0, 0.7, [(-3.0, 0.0)], 6.0, True, 4, 1, 2, 0.05, 1.0, None),
    ("DA_Building_Shelter", "MilSim.Structure.Shelter", "Schutzraum", (6.0, 4.0), 1, 2.5, "bunker", 15000.0, 0.2, [(-6.0, 0.0)], 4.0, False, 2, 6, 0, 0.0, 1.0, (0.4, 0.4, 0.38)),
    ("DA_Building_Hangar", "MilSim.Structure.Hangar", "Hangar", (25.0, 20.0), 1, 10.0, "sheet", 4000.0, 0.3, [(-25.0, 0.0), (25.0, 0.0)], 10.0, True, 8, 8, 0, 0.2, 1.0, None),
    ("DA_Building_Silo", "MilSim.Structure.Silo", "Silo/Wasserturm", (3.0, 3.0), 8, 3.0, "concrete", 3000.0, 0.7, [(-3.0, 0.0)], 6.0, True, 0, 0, 2, 0.05, 1.0, (0.6, 0.6, 0.58)),
    ("DA_Building_Greenhouse", "MilSim.Structure.Greenhouse", "Gewaechshaus", (15.0, 5.0), 1, 3.0, "glass", 300.0, 0.1, [(-15.0, 0.0), (15.0, 0.0)], 5.0, True, 8, 4, 0, 0.1, 1.0, (0.75, 0.85, 0.8)),
    ("DA_Building_Ruin", "MilSim.Structure.Ruin", "Ruine (vorbeschaedigt)", (6.0, 5.0), 2, 3.0, "brick", 1500.0, 0.3, [(-6.0, 0.0), (0.0, 5.0)], 4.0, False, 8, 3, 0, 0.1, 0.3, (0.45, 0.4, 0.36)),
]


def building_params2(room, open_plan, windows, interior, roof):
    p = unreal.MilBuildingParams()
    p.set_editor_property("room_size", room * 100.0)
    p.set_editor_property("open_plan", open_plan)
    p.set_editor_property("window_spacing", 400.0)
    p.set_editor_property("max_windows_per_floor", windows)
    p.set_editor_property("interior_per_floor", interior)
    p.set_editor_property("roof_slots", roof)
    return p


def create_new_buildings():
    for (name, tag, display, half, floors, floor_h, material, health, collapse, entrances, room, open_plan, windows, interior, roof, flamm,
         initial, color) in NEW_BUILDINGS:
        asset = get_or_create(name, unreal.MilStructureDefinition)
        asset.set_editor_property("structure_type", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("half_extent", unreal.Vector2D(half[0] * 100.0, half[1] * 100.0))
        asset.set_editor_property("height", floors * floor_h * 100.0)
        asset.set_editor_property("floors", floors)
        asset.set_editor_property("floor_height", floor_h * 100.0)
        asset.set_editor_property("solid", True)
        asset.set_editor_property("blocks_sight", True)
        asset.set_editor_property("protection", protection(MATERIALS[material]))
        asset.set_editor_property("concealment_factor", 1.0 if material == "glass" else 0.5)
        asset.set_editor_property("max_health", health)
        asset.set_editor_property("collapse_damage_fraction", collapse)
        asset.set_editor_property("build_work", 0.0)
        asset.set_editor_property("usable_fraction", 0.0)
        asset.set_editor_property("entrances", [unreal.Vector2D(x * 100.0, y * 100.0) for x, y in entrances])
        asset.set_editor_property("generator", building_params2(room, open_plan, windows, interior, roof))
        asset.set_editor_property("flammability", flamm)
        asset.set_editor_property("initial_health_fraction", initial)
        asset.set_editor_property("placeholder_color", unreal.LinearColor(color[0], color[1], color[2], 1.0) if color else unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
        asset.apply_generated_slots()  # Plaetze aus dem Generator (H2-M3)
        save(asset)
        log("Gebaeude {} ({} Plaetze)".format(display, len(asset.get_editor_property("slots"))))


N = unreal.MilObstacleNav
# (Asset, Tag, Name, halbe Ausdehnung m, Hoehe m, ObstacleNav, Sichtsperre, Wand (bSolid), Schutz, Tarnung, Fahrzeugfaktor, Farbe,
#  Deckungsplaetze je Seite, Lebenspunkte, Entzuendlichkeit)
NEW_TERRAIN = [
    ("DA_Terrain_RailEmbankment", "MilSim.Structure.RailEmbankment", "Bahndamm", (2.5, 20.0), 1.5, N.VEHICLE_BLOCKED, True, False, (0.2, 0.2, 0.5, 0.7), 0.6, 1.0, (0.35, 0.3, 0.25), 6, 100000.0, 0.0),
    ("DA_Terrain_Ditch", "MilSim.Structure.Ditch", "Graben/Bach", (1.5, 20.0), 0.1, N.NONE, False, False, (0.4, 0.3, 0.5, 0.9), 0.6, 0.3, (0.25, 0.3, 0.35), 6, 100000.0, 0.0),
    ("DA_Terrain_Embankment", "MilSim.Structure.Embankment", "Boeschung", (2.0, 15.0), 1.0, N.NONE, False, False, (0.4, 0.3, 0.6, 0.9), 0.7, 0.6, (0.3, 0.35, 0.2), 4, 100000.0, 0.0),
    ("DA_Terrain_Pylon", "MilSim.Structure.Pylon", "Hochspannungsmast", (2.0, 2.0), 30.0, N.BLOCKED, False, False, (1.0, 1.0, 1.0, 1.0), 1.0, 1.0, (0.5, 0.5, 0.55), 0, 2000.0, 0.0),
    ("DA_Terrain_PowerPole", "MilSim.Structure.PowerPole", "Strommast", (0.3, 0.3), 9.0, N.VEHICLE_BLOCKED, False, False, (1.0, 1.0, 1.0, 1.0), 1.0, 1.0, (0.4, 0.3, 0.2), 0, 300.0, 0.3),
    ("DA_Terrain_Avenue", "MilSim.Structure.Avenue", "Allee (Baumreihe)", (1.0, 25.0), 8.0, N.NONE, True, False, (0.8, 0.7, 0.95, 1.0), 0.6, 1.0, (0.12, 0.35, 0.1), 5, 3000.0, 0.3),
    ("DA_Terrain_RockPile", "MilSim.Structure.RockPile", "Steinhaufen", (1.5, 2.0), 1.2, N.VEHICLE_BLOCKED, False, False, (0.2, 0.25, 0.6, 0.6), 0.8, 1.0, (0.5, 0.5, 0.48), 1, 100000.0, 0.0),
    ("DA_Terrain_WoodPile", "MilSim.Structure.WoodPile", "Holzstapel", (1.0, 3.0), 1.5, N.VEHICLE_BLOCKED, False, False, (0.5, 0.4, 0.8, 0.9), 0.8, 1.0, (0.45, 0.3, 0.15), 1, 800.0, 0.6),
    ("DA_Terrain_Wreck", "MilSim.Structure.Wreck", "Fahrzeugwrack", (3.0, 1.5), 2.0, N.VEHICLE_BLOCKED, False, False, (0.3, 0.3, 0.7, 0.8), 0.8, 1.0, (0.25, 0.22, 0.2), 1, 2000.0, 0.1),
    ("DA_Terrain_Checkpoint", "MilSim.Structure.Checkpoint", "Kontrollpunkt (Schranke, Sandsaecke)", (1.0, 4.0), 1.2, N.VEHICLE_BLOCKED, False, False, (0.15, 0.2, 0.5, 0.8), 0.8, 1.0, (0.6, 0.55, 0.4), 2, 1500.0, 0.0),
]


def wall_positions(length, count):
    if count <= 0:
        return []
    step = length / (count + 1)
    return [-length / 2.0 + step * (i + 1) for i in range(count)]


def create_new_terrain():
    K = unreal.MilSlotKind
    for name, tag, display, half, height, nav, sight, solid, prot, conceal, speed, color, cover, health, flamm in NEW_TERRAIN:
        asset = get_or_create(name, unreal.MilStructureDefinition)
        hx, hy = half[0] * 100.0, half[1] * 100.0
        asset.set_editor_property("structure_type", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("half_extent", unreal.Vector2D(hx, hy))
        asset.set_editor_property("height", height * 100.0)
        asset.set_editor_property("floors", 0)
        asset.set_editor_property("solid", solid)
        asset.set_editor_property("blocks_sight", sight)
        asset.set_editor_property("obstacle_nav", nav)
        asset.set_editor_property("protection", protection(prot))
        asset.set_editor_property("concealment_factor", conceal)
        asset.set_editor_property("vehicle_speed_factor", speed)
        asset.set_editor_property("bridge_load_tons", 0.0)
        asset.set_editor_property("flammability", flamm)
        asset.set_editor_property("placeholder_color", unreal.LinearColor(color[0], color[1], color[2], 1.0))
        slots = []
        for y in wall_positions(2 * hy, cover):
            slots.append(slot(hx + 60.0, y, 0.0, 0, K.OPEN))
            slots.append(slot(-hx - 60.0, y, 180.0, 0, K.OPEN))
        asset.set_editor_property("slots", slots)
        asset.set_editor_property("max_health", health)
        asset.set_editor_property("build_work", 0.0)
        asset.set_editor_property("usable_fraction", 0.0)
        save(asset)
        log("Gelaende {}".format(display))


# ---------------------------------------------------------------- H2-M8 Ortschaftsbausteine 2.0

SETTLEMENTS = DATA_ROOT + "/Settlements"


def entry(structure, x, y, yaw=0.0):
    e = unreal.MilSettlementEntry()
    e.set_editor_property("structure", load(DATA_ROOT + "/Structures/" + structure))
    e.set_editor_property("offset", unreal.Vector2D(x * 100.0, y * 100.0))
    e.set_editor_property("yaw", yaw)
    return e


def road(x, y, hx, hy, yaw=0.0):
    r = unreal.MilSettlementRoad()
    r.set_editor_property("offset", unreal.Vector2D(x * 100.0, y * 100.0))
    r.set_editor_property("half_extent", unreal.Vector2D(hx * 100.0, hy * 100.0))
    r.set_editor_property("yaw", yaw)
    return r


# (Name, halbe Ausdehnung m, Eintraege, Strassen) - Ort in m, X vorn
BLOCKS2 = {
    # Spieltest-Befund S3-7 (nachgerechnet 2026-11-04): Mehrere Bauwerke standen im Band ihrer **eigenen**
    # Ortsstrasse. Gerechnet wird Rechteck gegen Rechteck (nicht nur der Mittelpunkt wie im alten Test), Ziel
    # ist 1 m Luft zwischen Strassenrand und Grundriss.
    "DA_Settlement_Square": ("Marktplatz", (45.0, 45.0),
        # Die Querstrasse lief 24 m in die Schule und 14 m in die Kirche: Sie endet jetzt davor, der Platz
        # bleibt die Kreuzung. Die Reihenhaeuser ruecken aus dem Band und stossen dabei aneinander.
        [("DA_Building_School", 0, 30, 180), ("DA_Building_ChurchTower", -25, -25, 0), ("DA_Building_Church", 5, -30, 0),
         ("DA_Building_Rowhouse", -32, 8, 90), ("DA_Building_Rowhouse", -32, 14, 90), ("DA_Building_House", 32, 10, -90),
         ("DA_Building_Ruin", 32, -12, -90), ("DA_Terrain_Wreck", 8, 8, 30), ("DA_Terrain_Avenue", 0, -6, 90)],
        [(0, 0, 45, 4), (0, 9.5, 4, 9.5, 0)]),
    "DA_Settlement_Plattenbau": ("Plattenbausiedlung", (60.0, 50.0),
        # Der Plattenbau ist 50 m lang: quergestellt lag er 11 m in der Strasse und ragte aus dem Baustein.
        # Jetzt steht er laengs - wie eine Plattenbauzeile an der Strasse.
        [("DA_Building_Plattenbau", -30, -30, 0), ("DA_Building_Plattenbau", 30, -30, 0), ("DA_Building_Plattenbau", -30, 30, 0),
         ("DA_Building_School", 30, 32, 0), ("DA_Building_Shelter", 0, 0, 0), ("DA_Terrain_PowerPole", 15, 18, 0),
         ("DA_Terrain_PowerPole", -15, 18, 0)],
        [(0, 12, 60, 4), (0, -12, 60, 4)]),
    "DA_Settlement_Station": ("Bahnhof", (60.0, 35.0),
        # Die Lagerhalle lag 5 m im Band der Bahnhofstrasse, das Silo stiess daran.
        [("DA_Building_Station", 0, -14, 0), ("DA_Terrain_RailEmbankment", 0, 8, 90), ("DA_Terrain_RailEmbankment", 40, 8, 90),
         ("DA_Terrain_RailEmbankment", -40, 8, 90), ("DA_Building_Warehouse", 38, -14, 0), ("DA_Terrain_WoodPile", -30, -6, 0),
         ("DA_Building_Silo", -45, -20, 0)],
        [(0, -28, 60, 3)]),
    "DA_Settlement_Checkpoint": ("Ortseingang mit Kontrollpunkt", (30.0, 20.0),
        # Das Gewaechshaus ist 30 m lang: quergestellt lag es 4 m in der Strasse. Jetzt steht es laengs daneben.
        [("DA_Terrain_Checkpoint", 0, 6, 90), ("DA_Terrain_Checkpoint", 0, -6, 90), ("DA_Terrain_Wreck", 14, 7, 20),
         ("DA_Building_House", -18, 14, 0), ("DA_Building_Greenhouse", -14, -13, 0), ("DA_Terrain_Ditch", 10, 18, 90),
         ("DA_Terrain_Embankment", 15, 13, 90)],
        [(0, 0, 30, 3)]),
}


def get_or_create_in(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, folder, cls, factory)


def create_settlements2():
    for name, (display, half, entries, roads) in BLOCKS2.items():
        asset = get_or_create_in(SETTLEMENTS, name, unreal.MilSettlementBlock)
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("entries", [entry(*e) for e in entries])
        asset.set_editor_property("roads", [road(*r) for r in roads])
        asset.set_editor_property("half_extent", unreal.Vector2D(half[0] * 100.0, half[1] * 100.0))
        save(asset)
        log("Ortschaftsbaustein {} ({} Bauwerke)".format(display, len(entries)))


def main():
    # Mit MILSIM_ONLY=settlements werden nur die Ortschaftsbausteine neu geschrieben. Gebraucht nach S3-7:
    # Die Gebaeude-Assets tragen von Hand nachgezogene Plaetze (Scripts/Python/fix_structure_slots.py, S4-3),
    # die ein vollstaendiger Lauf ueberschreiben wuerde.
    if os.environ.get("MILSIM_ONLY", "") == "settlements":
        create_settlements2()
        return
    create_ford()
    create_building_presets()
    set_flammability()
    create_new_buildings()
    create_new_terrain()
    create_settlements2()


main()
