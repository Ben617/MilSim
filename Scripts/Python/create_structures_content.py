"""Legt den Gebaeudekatalog des Kapitels Strukturen an (H-M1, idempotent). PLATZHALTER-Werte.

Je Gebaeude ein UMilStructureDefinition-Asset unter /Game/MilSim/Data/Structures (DA_Building_*): Grundriss, Geschosse,
Waende (bSolid: sperren Sicht, Schuesse, Bewegung), Eingaenge, Plaetze je Geschoss (Fenster rundum im Abstand von etwa 4 m,
Tueren an den Eingaengen, Dachplaetze, Innenplaetze), Schutz nach Wandmaterial, Lebenspunkte, Einsturz.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_structures_content.py" -unattended -nopause -nosplash
"""

import math
import unreal

DATA_ROOT = "/Game/MilSim/Data"
FOLDER = DATA_ROOT + "/Structures"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

WINDOW_OUTSET = 40.0   # Fensterplatz knapp vor der Wand: Sicht nach aussen, nicht durch die Wand
DOOR_OUTSET = 60.0

# Schutz je Wandmaterial (Schadensfaktor fuer Soldaten an Fenstern bzw. innen): Gewehr, Splitter, Steilfeuer, Panzerabwehr
MATERIALS = {
    "brick":    (0.35, 0.3, 0.6, 0.8),
    "concrete": (0.2, 0.2, 0.4, 0.6),
    "sheet":    (0.8, 0.6, 1.0, 1.0),
    "wood":     (0.7, 0.5, 0.9, 1.0),
}

# (Asset, Tag, Name, halbe Ausdehnung X/Y in m, Geschosse, Geschosshoehe m, Material, Lebenspunkte, Einsturzanteil, Dachplaetze,
#  Innenplaetze je Geschoss, Eingaenge als (x, y) in m, maximale Fenster je Geschoss)
BUILDINGS = [
    ("DA_Building_House", "MilSim.Structure.House", "Wohnhaus", (5.0, 4.0), 2, 3.0, "brick", 1500.0, 0.5, 2, 2, [(-5.0, 0.0)], 8),
    ("DA_Building_Rowhouse", "MilSim.Structure.Rowhouse", "Reihenhaus", (3.0, 5.0), 3, 3.0, "brick", 1500.0, 0.5, 1, 1, [(-3.0, 0.0)], 4),
    ("DA_Building_Apartment", "MilSim.Structure.Apartment", "Mehrfamilienhaus", (10.0, 6.0), 4, 3.0, "concrete", 5000.0, 0.6, 4, 3, [(-10.0, 0.0), (10.0, 0.0)], 12),
    ("DA_Building_Highrise", "MilSim.Structure.Highrise", "Hochhaus", (12.5, 12.5), 10, 3.0, "concrete", 12000.0, 0.8, 4, 2, [(-12.5, 0.0)], 8),
    ("DA_Building_Warehouse", "MilSim.Structure.Warehouse", "Lagerhalle", (20.0, 10.0), 1, 8.0, "sheet", 2000.0, 0.3, 0, 6, [(-20.0, 0.0), (20.0, 0.0)], 10),
    ("DA_Building_Farmhouse", "MilSim.Structure.Farm", "Bauernhaus", (7.5, 5.0), 2, 3.0, "brick", 2000.0, 0.5, 2, 2, [(-7.5, 0.0)], 8),
    ("DA_Building_Barn", "MilSim.Structure.Barn", "Scheune", (10.0, 6.0), 1, 6.0, "wood", 1000.0, 0.4, 0, 4, [(-10.0, 0.0)], 6),
    ("DA_Building_Church", "MilSim.Structure.Church", "Kirche", (15.0, 7.5), 1, 8.0, "concrete", 6000.0, 0.6, 2, 6, [(-15.0, 0.0)], 8),
    ("DA_Building_Industry", "MilSim.Structure.Industry", "Industriehalle", (30.0, 20.0), 2, 5.0, "concrete", 8000.0, 0.5, 4, 6, [(-30.0, 0.0), (0.0, -20.0)], 12),
    ("DA_Building_FuelStation", "MilSim.Structure.FuelStation", "Tankstelle", (7.5, 5.0), 1, 4.0, "sheet", 800.0, 0.3, 0, 2, [(-7.5, 0.0)], 4),
]


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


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


def slot(x, y, yaw, floor, kind):
    s = unreal.MilStructureSlot()
    s.set_editor_property("offset", unreal.Vector2D(x, y))
    s.set_editor_property("yaw", yaw)
    s.set_editor_property("floor", floor)
    s.set_editor_property("kind", kind)
    return s


def wall_positions(length, count):
    # count Positionen gleichmaessig auf einer Wand der Laenge length (cm), Abstand zu den Ecken
    if count <= 0:
        return []
    step = length / (count + 1)
    return [-length / 2.0 + step * (i + 1) for i in range(count)]


def make_slots(hx, hy, floors, roof, interior, entrances, max_windows):
    K = unreal.MilSlotKind
    slots = []
    # Fenster: je Wand nach Laenge (etwa alle 4 m), insgesamt hoechstens max_windows je Geschoss
    per_x = max(1, int(round(2 * hy / 400.0)))   # Waende vorn/hinten (laengs Y)
    per_y = max(1, int(round(2 * hx / 400.0)))   # Waende links/rechts (laengs X)
    total = 2 * per_x + 2 * per_y
    if total > max_windows:
        scale = max_windows / float(total)
        per_x = max(1, int(per_x * scale))
        per_y = max(1, int(per_y * scale))
    for floor in range(floors):
        for y in wall_positions(2 * hy, per_x):
            slots.append(slot(hx + WINDOW_OUTSET, y, 0.0, floor, K.WINDOW))      # vorn (+X)
            slots.append(slot(-hx - WINDOW_OUTSET, y, 180.0, floor, K.WINDOW))   # hinten (-X)
        for x in wall_positions(2 * hx, per_y):
            slots.append(slot(x, hy + WINDOW_OUTSET, 90.0, floor, K.WINDOW))     # rechts (+Y)
            slots.append(slot(x, -hy - WINDOW_OUTSET, -90.0, floor, K.WINDOW))   # links (-Y)
        for i in range(interior):
            angle = 2.0 * math.pi * i / max(1, interior)
            slots.append(slot(0.4 * hx * math.cos(angle), 0.4 * hy * math.sin(angle), 0.0, floor, K.INTERIOR))
    # Tueren an den Eingaengen (Erdgeschoss), Blick nach aussen
    for ex, ey in entrances:
        x, y = ex * 100.0, ey * 100.0
        yaw = math.degrees(math.atan2(y, x)) if (x or y) else 0.0
        nx, ny = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)))
        slots.append(slot(x + nx * DOOR_OUTSET, y + ny * DOOR_OUTSET, yaw, 0, K.DOOR))
    # Dach: Ecken nach innen versetzt, Blick nach aussen
    corners = [(1, 1), (-1, -1), (1, -1), (-1, 1)]
    for i in range(roof):
        sx, sy = corners[i % 4]
        slots.append(slot(sx * hx * 0.7, sy * hy * 0.7, math.degrees(math.atan2(sy, sx)), floors, K.ROOF))
    return slots


def protection(values):
    p = unreal.MilStructureProtection()
    p.set_editor_property("rifle", values[0])
    p.set_editor_property("fragment", values[1])
    p.set_editor_property("indirect", values[2])
    p.set_editor_property("anti_tank", values[3])
    return p


def main():
    for name, tag, display, half, floors, floor_h, material, health, collapse, roof, interior, entrances, max_windows in BUILDINGS:
        asset = get_or_create(FOLDER, name, unreal.MilStructureDefinition)
        hx, hy = half[0] * 100.0, half[1] * 100.0
        asset.set_editor_property("structure_type", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("half_extent", unreal.Vector2D(hx, hy))
        asset.set_editor_property("height", floors * floor_h * 100.0)
        asset.set_editor_property("floors", floors)
        asset.set_editor_property("floor_height", floor_h * 100.0)
        asset.set_editor_property("solid", True)
        asset.set_editor_property("entrances", [unreal.Vector2D(x * 100.0, y * 100.0) for x, y in entrances])
        asset.set_editor_property("slots", make_slots(hx, hy, floors, roof, interior, entrances, max_windows))
        asset.set_editor_property("protection", protection(MATERIALS[material]))
        asset.set_editor_property("concealment_factor", 0.6)
        asset.set_editor_property("max_health", health)
        asset.set_editor_property("collapse_damage_fraction", collapse)
        asset.set_editor_property("direct_hit_radius", 300.0)
        asset.set_editor_property("build_work", 0.0)
        asset.set_editor_property("usable_fraction", 0.0)
        save(asset)
        log("Gebaeude {}: {} Geschosse, {} Plaetze".format(display, floors, len(asset.get_editor_property("slots"))))
    log("Gebaeudekatalog (H-M1) fertig")


main()
