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


def slot(x, y, yaw=0.0, floor=0, kind=None, arc=0.0):
    s = unreal.MilStructureSlot()
    s.set_editor_property("offset", unreal.Vector2D(x, y))
    s.set_editor_property("yaw", yaw)
    s.set_editor_property("floor", floor)
    if kind is not None:
        s.set_editor_property("kind", getattr(unreal.MilSlotKind, kind.upper()))
    s.set_editor_property("fire_arc", arc)
    return s


def embrasure(x, y, arc):
    """FW-M5: Platz an einer Scharte (Schussfeld = halber Oeffnungswinkel der Scharte)."""
    return slot(x, y, 0.0, 0, "Window", arc)


def inside(x, y):
    """FW-M5: Platz im Innenraum (verdeckt, nicht beschiessbar)."""
    return slot(x, y, 0.0, 0, "Interior")


# FW-M5: Plaetze der eingegrabenen Bunker - vier an den beiden Scharten, zwei im Innenraum (passend zu den Modellen)
BUNKER_SLOTS = [embrasure(165, -185, 35), embrasure(165, -115, 35), embrasure(165, 115, 35), embrasure(165, 185, 35),
                inside(-60, 120), inside(-60, 220)]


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
    ("DA_Structure_Bunker", "MilSim.Structure.Bunker", "Bunker Holz", (300, 400), 130,
     BUNKER_SLOTS, (0.05, 0.1, 0.15, 0.6), 0.6, 4000, 3600, 40,
     ["MilSim.Ability.Fortify"]),
    # Kapitel FW (FW-M3): Bunker Beton (Holz = DA_Structure_Bunker) und Kampfstaende je Holz/Beton. Kampfstand: kleine
    # Stellung mit Decke und Erdabdeckung, Scharte nach vorn, Eingang hinten. Beton schuetzt besser, haelt laenger,
    # braucht mehr Arbeit und das Gut Beton statt Baumaterial (BUILD_SUPPLY). PLATZHALTER-Werte.
    ("DA_Structure_BunkerConcrete", "MilSim.Structure.BunkerConcrete", "Bunker Beton", (300, 400), 130,
     BUNKER_SLOTS, (0.03, 0.05, 0.08, 0.4), 0.65, 8000, 5400, 40,
     ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosRifleWood", "MilSim.Structure.FightPosRifleWood", "Kampfstand Schuetzen (Holz)", (130, 130), 110,
     [embrasure(30, -30, 40), embrasure(30, 30, 40)], (0.08, 0.12, 0.2, 0.65), 0.6, 900, 900, 8, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosRifleConcrete", "MilSim.Structure.FightPosRifleConcrete", "Kampfstand Schuetzen (Beton)", (130, 130), 110,
     [embrasure(30, -30, 40), embrasure(30, 30, 40)], (0.04, 0.06, 0.1, 0.45), 0.65, 2200, 1500, 10, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosMGWood", "MilSim.Structure.FightPosMGWood", "Kampfstand MG (Holz)", (150, 160), 110,
     [embrasure(45, 0, 35), inside(-20, -70)], (0.08, 0.12, 0.2, 0.65), 0.6, 1000, 1100, 10, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosMGConcrete", "MilSim.Structure.FightPosMGConcrete", "Kampfstand MG (Beton)", (150, 160), 110,
     [embrasure(45, 0, 35), inside(-20, -70)], (0.04, 0.06, 0.1, 0.45), 0.65, 2600, 1800, 12, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosATWood", "MilSim.Structure.FightPosATWood", "Kampfstand Panzerabwehr (Holz)", (170, 190), 120,
     [embrasure(60, 0, 45), inside(-30, -90)], (0.08, 0.12, 0.2, 0.65), 0.6, 1100, 1300, 12, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosATConcrete", "MilSim.Structure.FightPosATConcrete", "Kampfstand Panzerabwehr (Beton)", (170, 190), 120,
     [embrasure(60, 0, 45), inside(-30, -90)], (0.04, 0.06, 0.1, 0.45), 0.65, 2800, 2100, 14, ["MilSim.Ability.Fortify"]),
    # Kapitel GK (GK-M4): offene Kampfstaende ohne Decke, eine Ausfuehrung (Holz/Sandsack). Plaetze an der Brustwehr
    # mit weitem Schussfeld; schuetzen nach vorn gegen Gewehr und Splitter, kaum gegen Steilfeuer. PLATZHALTER-Werte.
    ("DA_Structure_FightPosRifleOpen", "MilSim.Structure.FightPosRifleOpen", "Kampfstand Schuetzen (offen)", (115, 130), 60,
     [embrasure(40, -40, 65), embrasure(40, 40, 65)], (0.18, 0.3, 0.6, 0.85), 0.75, 700, 500, 4, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosMGOpen", "MilSim.Structure.FightPosMGOpen", "Kampfstand MG (offen)", (130, 150), 60,
     [embrasure(55, 0, 70), embrasure(40, -75, 55)], (0.18, 0.3, 0.6, 0.85), 0.75, 800, 650, 5, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_FightPosATOpen", "MilSim.Structure.FightPosATOpen", "Kampfstand Panzerabwehr (offen)", (145, 175), 60,
     [embrasure(70, 0, 70), embrasure(50, -95, 55)], (0.18, 0.3, 0.6, 0.85), 0.75, 900, 800, 6, ["MilSim.Ability.Fortify"]),
    # Kapitel S (S-M6/S-M7): Fahrzeugstellung, Unterstand am Graben, Hoehle/Stollen
    ("DA_Structure_VehiclePit", "MilSim.Structure.VehiclePit", "Fahrzeugstellung (Wanne)", (400, 300), 150, [],
     (0.3, 0.3, 0.5, 0.7), 0.8, 1500, 1800, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_Dugout", "MilSim.Structure.Dugout", "Unterstand am Graben", (200, 250), 70,
     [inside(60, -130), inside(60, 130), inside(-50, -130), inside(-50, 130)], (0.05, 0.08, 0.12, 0.8), 0.6, 1200, 1200, 12,
     ["MilSim.Ability.Fortify"]),
    ("DA_Structure_Cave", "MilSim.Structure.Cave", "Hoehle/Stollen", (250, 300), 200,
     [slot(0, -100, 0, 0, "Interior"), slot(0, 0, 0, 0, "Interior"), slot(0, 100, 0, 0, "Interior")],
     (0.0, 0.02, 0.05, 0.5), 0.5, 3000, 2400, 0, ["MilSim.Ability.Fortify"]),
    # Kapitel FW (FW-M1): eingegrabene Grabenabschnitte von 3 m und ihre Eckstuecke (Eckstuecke zuerst - die Abschnitte
    # verweisen auf sie). Flach: Sohle 0,9 m (kniend gedeckt), tief: 1,8 m (stehend gedeckt, Schuetzenauftritt).
    ("DA_Structure_TrenchCornerShallow", "MilSim.Structure.TrenchCornerShallow", "Grabenecke flach", (160, 90), 40,
     [slot(0, 0)], (0.25, 0.35, 0.45, 0.75), 0.8, 300, 120, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_TrenchCornerDeep", "MilSim.Structure.TrenchCornerDeep", "Grabenecke tief", (180, 90), 50,
     [slot(0, 0)], (0.12, 0.22, 0.3, 0.65), 0.75, 400, 260, 0, ["MilSim.Ability.Fortify"]),
    # FW-M4: Stirnwand am offenen Linienende und Stueck des Verbindungsgrabens (nicht einzeln baubar - kommen mit
    # dem Graben bzw. mit dem Bauwerk am Graben)
    ("DA_Structure_TrenchEndShallow", "MilSim.Structure.TrenchEndShallow", "Grabenende flach", (160, 40), 40,
     [], (0.25, 0.35, 0.45, 0.75), 0.8, 200, 60, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_TrenchEndDeep", "MilSim.Structure.TrenchEndDeep", "Grabenende tief", (180, 40), 50,
     [], (0.12, 0.22, 0.3, 0.65), 0.75, 250, 120, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_TrenchConnectorShallow", "MilSim.Structure.TrenchConnectorShallow", "Verbindungsgraben flach", (160, 50), 40,
     [], (0.25, 0.35, 0.45, 0.75), 0.8, 200, 50, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_TrenchConnectorDeep", "MilSim.Structure.TrenchConnectorDeep", "Verbindungsgraben tief", (180, 50), 50,
     [], (0.12, 0.22, 0.3, 0.65), 0.75, 250, 110, 0, ["MilSim.Ability.Fortify"]),
    # FW-M6: Tunnelabschnitt (3 m, 2 m unter Gelaende, abgestuetzt) - nach Zeichnung zwischen zwei eingegrabenen Bauwerken
    # bzw. Graeben; kein Schutz noetig (Durchgehende sind verdeckt), Einsturz nur durch schwere Treffer (TUNNEL)
    ("DA_Structure_Tunnel", "MilSim.Structure.Tunnel", "Tunnel (Abschnitt 3 m)", (80, 150), 10,
     [], (1.0, 1.0, 1.0, 1.0), 1.0, 400, 1500, 6, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_TrenchShallow", "MilSim.Structure.TrenchShallow", "Schuetzengraben flach (0,9 m)", (160, 150), 40,
     [slot(30, 0)], (0.25, 0.35, 0.45, 0.75), 0.8, 300, 150, 0, ["MilSim.Ability.Fortify"]),
    ("DA_Structure_TrenchDeep", "MilSim.Structure.TrenchDeep", "Schuetzengraben tief (1,8 m)", (180, 150), 50,
     [slot(30, 0)], (0.12, 0.22, 0.3, 0.65), 0.75, 400, 330, 0, ["MilSim.Ability.Fortify"]),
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
    "DA_Structure_TrenchShallow": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_TrenchDeep": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_TrenchCornerShallow": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_TrenchCornerDeep": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_Tunnel": ((0.0, 0.0, 1.0, 1.0), 0.0),     # FW-M6: Verschuetten regelt der Tunnel selbst
    "DA_Structure_TrenchEndShallow": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_TrenchEndDeep": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_TrenchConnectorShallow": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_TrenchConnectorDeep": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_Foxhole": ((0.0, 0.02, 0.2, 3.0), 0.0),
    "DA_Structure_Trench": ((0.0, 0.01, 0.1, 3.0), 0.0),
    "DA_Structure_Sandbag": ((0.0, 0.05, 0.3, 3.0), 0.0),
    "DA_Structure_MGNest": ((0.0, 0.05, 0.3, 3.0), 0.0),
    "DA_Structure_Bunker": ((0.0, 0.0, 0.2, 30.0), 0.6),        # haelt Steilfeuer, faellt durch eine Sprengladung
    "DA_Structure_BunkerConcrete": ((0.0, 0.0, 0.1, 15.0), 0.6),  # FW-M3: Beton - halber Schaden durch Sprengladungen
    "DA_Structure_FightPosRifleWood": ((0.0, 0.02, 0.25, 20.0), 0.5),
    "DA_Structure_FightPosMGWood": ((0.0, 0.02, 0.25, 20.0), 0.5),
    "DA_Structure_FightPosATWood": ((0.0, 0.02, 0.25, 20.0), 0.5),
    "DA_Structure_FightPosRifleConcrete": ((0.0, 0.0, 0.12, 10.0), 0.6),
    "DA_Structure_FightPosMGConcrete": ((0.0, 0.0, 0.12, 10.0), 0.6),
    "DA_Structure_FightPosATConcrete": ((0.0, 0.0, 0.12, 10.0), 0.6),
    "DA_Structure_FightPosRifleOpen": ((0.0, 0.03, 0.3, 4.0), 0.0),   # GK-M4: ohne Decke - nichts stuerzt ein
    "DA_Structure_FightPosMGOpen": ((0.0, 0.03, 0.3, 4.0), 0.0),
    "DA_Structure_FightPosATOpen": ((0.0, 0.03, 0.3, 4.0), 0.0),
    "DA_Structure_Building": ((0.0, 0.05, 0.6, 10.0), 0.5),     # Einsturz nach Artillerie/Sprengung
    "DA_Structure_Wire": ((0.0, 0.5, 1.0, 5.0), 0.0),           # Handgranaten/Sprengung zerreissen den Draht
    "DA_Structure_TankTrap": ((0.0, 0.0, 0.1, 5.0), 0.0),       # eine Sprengladung (150 x 5 = 750 > 600)
    "DA_Structure_Barricade": ((0.0, 0.1, 0.5, 5.0), 0.0),
    "DA_Structure_VehiclePit": ((0.0, 0.02, 0.2, 3.0), 0.0),
    "DA_Structure_Dugout": ((0.0, 0.0, 0.15, 10.0), 0.4),
    "DA_Structure_Cave": ((0.0, 0.0, 0.05, 5.0), 0.3),
}


# Deckungssektor (S-M6): halber Oeffnungswinkel um die Frontrichtung; von hinten ist die Stellung offen.
# 0 = rundum (Bunker mit Decke, Hoehle, Gebaeude).
COVER_SECTOR = {
    "DA_Structure_TrenchShallow": 110.0,
    "DA_Structure_TrenchDeep": 110.0,
    "DA_Structure_TrenchCornerShallow": 110.0,
    "DA_Structure_TrenchCornerDeep": 110.0,
    "DA_Structure_TrenchEndShallow": 110.0,
    "DA_Structure_TrenchEndDeep": 110.0,
    "DA_Structure_TrenchConnectorShallow": 110.0,
    "DA_Structure_TrenchConnectorDeep": 110.0,
    "DA_Structure_Foxhole": 110.0,
    "DA_Structure_Trench": 110.0,
    "DA_Structure_Sandbag": 100.0,
    "DA_Structure_MGNest": 90.0,
    "DA_Structure_VehiclePit": 100.0,
    "DA_Structure_Bunker": 150.0,
    "DA_Structure_BunkerConcrete": 150.0,
    "DA_Structure_FightPosRifleWood": 150.0,
    "DA_Structure_FightPosRifleConcrete": 150.0,
    "DA_Structure_FightPosMGWood": 150.0,
    "DA_Structure_FightPosMGConcrete": 150.0,
    "DA_Structure_FightPosATWood": 150.0,
    "DA_Structure_FightPosATConcrete": 150.0,
    "DA_Structure_FightPosRifleOpen": 110.0,    # GK-M4: nach hinten offen wie der Graben
    "DA_Structure_FightPosMGOpen": 110.0,
    "DA_Structure_FightPosATOpen": 110.0,
}


# FW-M4: Linienende und Verbindungsstueck je Graben
TRENCH_PARTS = {
    "DA_Structure_TrenchShallow": ("DA_Structure_TrenchEndShallow", "DA_Structure_TrenchConnectorShallow"),
    "DA_Structure_TrenchDeep": ("DA_Structure_TrenchEndDeep", "DA_Structure_TrenchConnectorDeep"),
}

# FW-M4: an bzw. in Graeben baubar, Eingang (lokal, cm; dorthin fuehrt der Verbindungsgraben) - passend zu den Modellen
TRENCH_ATTACH = {
    # K7-5: Unreal spiegelt die Blender-Modelle an Y - die Tuer (Blender y = -1,2 m) liegt im Spiel bei +1,2 m
    "DA_Structure_Bunker": (-230, 120),
    "DA_Structure_BunkerConcrete": (-230, 120),
    "DA_Structure_Dugout": (-170, 0),
    "DA_Structure_FightPosRifleWood": (-95, 0),
    "DA_Structure_FightPosRifleConcrete": (-95, 0),
    "DA_Structure_FightPosMGWood": (-115, 0),
    "DA_Structure_FightPosMGConcrete": (-115, 0),
    "DA_Structure_FightPosATWood": (-135, 0),
    "DA_Structure_FightPosATConcrete": (-135, 0),
    "DA_Structure_FightPosRifleOpen": (-95, 0),     # GK-M4: Eingang hinten in der Mitte (Grube ix + 0,3 m)
    "DA_Structure_FightPosMGOpen": (-110, 0),
    "DA_Structure_FightPosATOpen": (-125, 0),
}

# Kapitel FW (FW-M3): Gut, aus dem das Baumaterial bezahlt wird (fehlt = MilSim.Supply.BuildMaterial, also Holz/Sandsaecke)
BUILD_SUPPLY = {
    "DA_Structure_BunkerConcrete": "MilSim.Supply.Concrete",
    "DA_Structure_FightPosRifleConcrete": "MilSim.Supply.Concrete",
    "DA_Structure_FightPosMGConcrete": "MilSim.Supply.Concrete",
    "DA_Structure_FightPosATConcrete": "MilSim.Supply.Concrete",
}


OBSTACLE_NAV = {
    "DA_Structure_TrenchShallow": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchDeep": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchCornerShallow": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchCornerDeep": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchEndShallow": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchEndDeep": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchConnectorShallow": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_TrenchConnectorDeep": unreal.MilObstacleNav.TRENCH,
    "DA_Structure_Trench": unreal.MilObstacleNav.TRENCH,      # S-M7: eigener Weg im Graben (begehbar, gedeckt)
    "DA_Structure_Wire": unreal.MilObstacleNav.COSTLY,
    "DA_Structure_TankTrap": unreal.MilObstacleNav.VEHICLE_BLOCKED,
    "DA_Structure_Barricade": unreal.MilObstacleNav.VEHICLE_BLOCKED,
}


# Kapitel FW: Grabtiefe (cm), Grube der Grabmaske (halbe X/Y, cm), Abschnittslaenge (cm), Eckstueck
FIELDWORKS = {
    "DA_Structure_TrenchShallow": (90, (60, 155), 300, "DA_Structure_TrenchCornerShallow"),
    "DA_Structure_TrenchDeep": (180, (60, 155), 300, "DA_Structure_TrenchCornerDeep"),
    "DA_Structure_TrenchCornerShallow": (90, (60, 95), 0, None),
    "DA_Structure_TrenchCornerDeep": (180, (60, 95), 0, None),
    # FW-M4: Stirnwand (Grube bis 10 cm vor die Wand bei +Y) und Verbindungsstueck (1 m, etwas ueberlappend)
    "DA_Structure_TrenchEndShallow": (90, (60, 35), 0, None),
    "DA_Structure_TrenchEndDeep": (180, (60, 35), 0, None),
    "DA_Structure_TrenchConnectorShallow": (90, (60, 55), 0, None),
    "DA_Structure_TrenchConnectorDeep": (180, (60, 55), 0, None),
    # FW-M3: Kampfstaende 0,8 m eingegraben, Grube = Innenraum (Modell: Koerper hx-0,35 / hy-0,15, Wand 0,32 m)
    "DA_Structure_FightPosRifleWood": (80, (65, 85), 0, None),
    "DA_Structure_FightPosRifleConcrete": (80, (65, 85), 0, None),
    "DA_Structure_FightPosMGWood": (80, (85, 115), 0, None),
    "DA_Structure_FightPosMGConcrete": (80, (85, 115), 0, None),
    "DA_Structure_FightPosATWood": (80, (105, 145), 0, None),
    "DA_Structure_FightPosATConcrete": (80, (105, 145), 0, None),
    # GK-M4: offene Kampfstaende 0,8 m, Grube = Raum innerhalb der Verschalung (Modell: hx - 0,5 / hy - 0,35)
    "DA_Structure_FightPosRifleOpen": (80, (65, 95), 0, None),
    "DA_Structure_FightPosMGOpen": (80, (80, 115), 0, None),
    "DA_Structure_FightPosATOpen": (80, (95, 140), 0, None),
    # FW-M5: Bunker 1,5 m eingegraben (Decke 0,55 m ueber Gelaende, Scharten knapp darueber), Unterstand ganz in der
    # Erde (Sohle 1,8 m wie der tiefe Graben); Grube = Innenraum (bis in die Wand)
    "DA_Structure_Bunker": (150, (205, 315), 0, None),
    "DA_Structure_BunkerConcrete": (150, (205, 315), 0, None),
    "DA_Structure_Dugout": (180, (150, 210), 0, None),
}

# FW-M6: Tunnel - Abschnittslaenge (cm), Sohle unter Gelaende (cm), kleinste Sprengwirkung, die ihn trifft (Granatwerfer
# 110 nicht, Artillerie ab 150, Sprengladung 150, Bomben ja), Grube fuer die Schnittansicht (halbe X/Y, cm)
TUNNEL = {
    "DA_Structure_Tunnel": (300, 200, 140, (60, 155)),
}

# FW-M5: Eingangsgraben frei gebauter, eingegrabener Bauwerke (Stueck, Stirnwand, Laenge cm)
ENTRANCE_TRENCH = {
    "DA_Structure_Bunker": ("DA_Structure_TrenchConnectorDeep", "DA_Structure_TrenchEndDeep", 250),
    "DA_Structure_BunkerConcrete": ("DA_Structure_TrenchConnectorDeep", "DA_Structure_TrenchEndDeep", 250),
    "DA_Structure_Dugout": ("DA_Structure_TrenchConnectorDeep", "DA_Structure_TrenchEndDeep", 250),
    # Spieltest 2026-11-16: einzeln gesetzte Kampfstaende (nicht am Graben) bekommen einen kurzen flachen Eingangsgraben -
    # ihr Eingang hinten fuehrte sonst ins Leere. Am Graben eingebaut entfaellt er (PlaceFinishedAttached/StartBuildAttached).
    **{name: ("DA_Structure_TrenchConnectorShallow", "DA_Structure_TrenchEndShallow", 250) for name in (
        "DA_Structure_FightPosRifleWood", "DA_Structure_FightPosRifleConcrete", "DA_Structure_FightPosMGWood",
        "DA_Structure_FightPosMGConcrete", "DA_Structure_FightPosATWood", "DA_Structure_FightPosATConcrete",
        "DA_Structure_FightPosRifleOpen", "DA_Structure_FightPosMGOpen", "DA_Structure_FightPosATOpen")},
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
        asset.set_editor_property("build_supply", make_tag(BUILD_SUPPLY[name]) if name in BUILD_SUPPLY else unreal.GameplayTag())
        asset.set_editor_property("required_abilities", make_tags(abilities))
        damage, collapse = STRUCTURE_DAMAGE.get(name, ((0.0, 0.1, 1.0, 2.0), 0.0))
        asset.set_editor_property("structure_damage", protection(*damage))
        asset.set_editor_property("collapse_damage_fraction", collapse)
        asset.set_editor_property("obstacle_nav", OBSTACLE_NAV.get(name, unreal.MilObstacleNav.NONE))
        asset.set_editor_property("cover_sector", COVER_SECTOR.get(name, 0.0))
        dig, pit, piece, corner = FIELDWORKS.get(name, (0, (0, 0), 0, None))
        asset.set_editor_property("dig_depth", float(dig))
        asset.set_editor_property("dig_half_extent", unreal.Vector2D(pit[0], pit[1]))
        asset.set_editor_property("line_segment_length", float(piece))
        asset.set_editor_property("line_corner", eal.load_asset(FOLDER + "/" + corner) if corner else None)
        end, connector = TRENCH_PARTS.get(name, (None, None))
        asset.set_editor_property("line_end", eal.load_asset(FOLDER + "/" + end) if end else None)
        asset.set_editor_property("line_connector", eal.load_asset(FOLDER + "/" + connector) if connector else None)
        if name in TUNNEL:
            piece_len, depth, min_blast, pit = TUNNEL[name]
            asset.set_editor_property("line_segment_length", float(piece_len))
            asset.set_editor_property("dig_half_extent", unreal.Vector2D(pit[0], pit[1]))
        asset.set_editor_property("tunnel", name in TUNNEL)
        asset.set_editor_property("tunnel_depth", float(TUNNEL[name][1]) if name in TUNNEL else 0.0)
        asset.set_editor_property("min_blast_damage", float(TUNNEL[name][2]) if name in TUNNEL else 0.0)
        piece, end_wall, length = ENTRANCE_TRENCH.get(name, (None, None, 0))
        asset.set_editor_property("entrance_trench", eal.load_asset(FOLDER + "/" + piece) if piece else None)
        asset.set_editor_property("entrance_trench_end", eal.load_asset(FOLDER + "/" + end_wall) if end_wall else None)
        asset.set_editor_property("entrance_trench_length", float(length))
        entrance = TRENCH_ATTACH.get(name)
        asset.set_editor_property("trench_attach", entrance is not None)
        asset.set_editor_property("entrance_offset", unreal.Vector2D(*(entrance or (0, 0))))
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
