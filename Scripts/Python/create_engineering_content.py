"""Legt die Bauwerke und das Faehigkeitsprofil der Pioniere an (Kapitel Pioniere, ENG-M1; idempotent, docs/CONCEPT_ENGINEERING.md).

Bauwerke /Game/MilSim/Data/Structures/DA_Structure_*: Grundriss, Plaetze, Schutz je Bedrohung (Schadensfaktor), Bauarbeit,
Material, Faehigkeit. Pionier: Faehigkeiten Fortify, Obstacle, MineLaying, MineClearing, Breaching, EOD (zusaetzlich zu Demolition).
PLATZHALTER-Werte.

Voraussetzung: create_specialization_content.py (DA_Unit_Pioneer).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_engineering_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
FOLDER = DATA_ROOT + "/Structures"
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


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


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def slot(x, y, yaw=0.0):
    s = unreal.MilStructureSlot()
    s.set_editor_property("offset", unreal.Vector2D(x, y))
    s.set_editor_property("yaw", yaw)
    return s


def protection(rifle, fragment, indirect, anti_tank):
    p = unreal.MilStructureProtection()
    p.set_editor_property("rifle", rifle)
    p.set_editor_property("fragment", fragment)
    p.set_editor_property("indirect", indirect)
    p.set_editor_property("anti_tank", anti_tank)
    return p


# (Asset, Tag, Name, halbe Ausdehnung X/Y, Hoehe, Plaetze, Schutz Gewehr/Splitter/Steilfeuer/Panzerabwehr, Tarnung, LP,
#  Arbeit (Soldaten-s), Material, Faehigkeiten)
STRUCTURES = [
    ("DA_Structure_Foxhole", "MilSim.Structure.Foxhole", "Schuetzenloch", (80, 120), 30, [slot(0, -50), slot(0, 50)],
     (0.25, 0.35, 0.5, 0.8), 0.8, 300, 120, 0, []),
    ("DA_Structure_Trench", "MilSim.Structure.Trench", "Schuetzengraben (Abschnitt 12 m)", (100, 600), 30,
     [slot(0, -450), slot(0, -150), slot(0, 150), slot(0, 450)], (0.2, 0.3, 0.4, 0.7), 0.8, 800, 600, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_Sandbag", "MilSim.Structure.Sandbag", "Sandsackstellung", (100, 200), 80, [slot(-30, -100), slot(-30, 0), slot(-30, 100)],
     (0.25, 0.5, 0.8, 0.8), 0.9, 600, 240, 4, []),
    ("DA_Structure_MGNest", "MilSim.Structure.MGNest", "MG-Stellung", (150, 150), 80, [slot(-20, -40), slot(-20, 60)],
     (0.2, 0.4, 0.7, 0.8), 0.7, 700, 360, 6, []),
    ("DA_Structure_Bunker", "MilSim.Structure.Bunker", "Unterstand/Bunker", (300, 400), 220,
     [slot(150, -250), slot(150, -80), slot(150, 80), slot(150, 250), slot(-100, 0)], (0.05, 0.1, 0.15, 0.6), 0.6, 4000, 3600, 40,
     ["MilSim.Ability.Fortify"]),
    # Sperren (ENG-M4): keine Plaetze, kein Schutz; Wirkung ueber das Navmesh
    ("DA_Structure_Wire", "MilSim.Structure.Wire", "Stacheldraht (10 m)", (60, 500), 80, [], (1.0, 1.0, 1.0, 1.0), 1.0, 100, 120, 2,
     ["MilSim.Ability.Obstacle"]),
    ("DA_Structure_TankTrap", "MilSim.Structure.TankTrap", "Panzersperre (Hoecker, 10 m)", (75, 500), 120, [], (1.0, 1.0, 1.0, 1.0), 1.0, 600,
     600, 10, ["MilSim.Ability.Obstacle"]),
    ("DA_Structure_Barricade", "MilSim.Structure.Barricade", "Barrikade (8 m)", (100, 400), 150, [], (0.5, 0.6, 1.0, 1.0), 1.0, 300,
     240, 4, []),
    # Gebaeude (Platzhalter, nur Szenario): Fenster-/Dachplaetze an der Vorderseite und den Seiten, Innenraum als Zone
    ("DA_Structure_Building", "MilSim.Structure.Building", "Gebaeude (Platzhalter)", (600, 800), 600,
     [slot(550, -500), slot(550, 0), slot(550, 500), slot(0, -750, -90), slot(0, 750, 90), slot(-550, 0, 180)],
     (0.3, 0.3, 0.5, 0.8), 0.7, 3000, 99999, 9999, ["MilSim.Ability.Fortify"]),
]


# Schaden am Bauwerk je Bedrohung (Faktor auf den Sprengschaden) und Einsturz (ENG-M3)
STRUCTURE_DAMAGE = {
    "DA_Structure_Foxhole": ((0.0, 0.02, 0.2, 3.0), 0.0),
    "DA_Structure_Trench": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_Sandbag": ((0.0, 0.05, 0.3, 3.0), 0.0),
    "DA_Structure_MGNest": ((0.0, 0.05, 0.3, 3.0), 0.0),
    "DA_Structure_Bunker": ((0.0, 0.0, 0.2, 30.0), 0.6),        # haelt Steilfeuer, faellt durch eine Sprengladung
    "DA_Structure_Building": ((0.0, 0.05, 0.6, 10.0), 0.5),     # Einsturz nach Artillerie/Sprengung
    "DA_Structure_Wire": ((0.0, 0.5, 1.0, 5.0), 0.0),           # Handgranaten/Sprengung zerreissen den Draht
    "DA_Structure_TankTrap": ((0.0, 0.0, 0.1, 5.0), 0.0),       # eine Sprengladung (150 x 5 = 750 > 600)
    "DA_Structure_Barricade": ((0.0, 0.1, 0.5, 5.0), 0.0),
}


OBSTACLE_NAV = {
    "DA_Structure_Wire": unreal.MilObstacleNav.COSTLY,
    "DA_Structure_TankTrap": unreal.MilObstacleNav.VEHICLE_BLOCKED,
    "DA_Structure_Barricade": unreal.MilObstacleNav.VEHICLE_BLOCKED,
}


def main():
    for name, tag, display, half, height, slots, prot, conceal, health, work, material, abilities in STRUCTURES:
        asset = get_or_create(FOLDER, name, unreal.MilStructureDefinition)
        asset.set_editor_property("structure_type", make_tag(tag))
        asset.set_editor_property("display_name", display)
        asset.set_editor_property("half_extent", unreal.Vector2D(half[0], half[1]))
        asset.set_editor_property("height", float(height))
        asset.set_editor_property("slots", slots)
        asset.set_editor_property("protection", protection(*prot))
        asset.set_editor_property("concealment_factor", conceal)
        asset.set_editor_property("max_health", float(health))
        asset.set_editor_property("build_work", float(work))
        asset.set_editor_property("build_material", float(material))
        asset.set_editor_property("required_abilities", make_tags(abilities))
        damage, collapse = STRUCTURE_DAMAGE.get(name, ((0.0, 0.1, 1.0, 2.0), 0.0))
        asset.set_editor_property("structure_damage", protection(*damage))
        asset.set_editor_property("collapse_damage_fraction", collapse)
        asset.set_editor_property("obstacle_nav", OBSTACLE_NAV.get(name, unreal.MilObstacleNav.NONE))
        save(asset)
        log("Bauwerk {} ({})".format(name, display))
    pioneer = eal.load_asset(DATA_ROOT + "/Units/DA_Unit_Pioneer")
    pioneer.set_editor_property("abilities", make_tags(["MilSim.Ability.Demolition", "MilSim.Ability.Fortify", "MilSim.Ability.Obstacle",
                                                        "MilSim.Ability.MineLaying", "MilSim.Ability.MineClearing", "MilSim.Ability.Breaching",
                                                        "MilSim.Ability.EOD"]))
    save(pioneer)
    log("Pionier: Faehigkeitsprofil gesetzt")
    log("Pionier-Inhalte (ENG-M1) fertig")


main()
