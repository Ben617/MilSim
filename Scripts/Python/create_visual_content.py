"""Legt die Darstellungssaetze und den Darstellungskatalog an (idempotent, GR-M1/GR-M2).

Ab GR-M3 fuehren Soldat und Fahrzeug zusaetzlich eine Teileliste (zusammengesetzter Platzhalter).

Ein Satz je Schluessel MilSim.Visual.*, mit genau der Platzhalterform, Groesse und Farbe, die der
Code vor GR-M2 fest geladen hat. Damit aendert die Umstellung der 14 Austauschpunkte das Bild nicht.
Alle Saetze haben content_expected = False: sie sind bewusste Platzhalter, kein Mangel. Sobald ein
echtes Modell vorliegt, wird es im Satz eingetragen und content_expected gesetzt.

Material wird nur dort gefuellt, wo der Code heute ausdruecklich eines setzt (Nebel und Bauvorschau:
halbtransparentes M_WaterPlaceholder). Ueberall sonst bleibt das Material des Meshes unberuehrt.

Voraussetzung: create_phase1_content.py (wegen /Game/MilSim/Materials).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_visual_content.py" -unattended -nopause -nosplash
"""

import unreal

FOLDER = "/Game/MilSim/Data/Visuals"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

WATER = "/Game/MilSim/Materials/M_WaterPlaceholder.M_WaterPlaceholder"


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


SHAPE = {
    "cube": unreal.MilPlaceholderShape.CUBE,
    "cylinder": unreal.MilPlaceholderShape.CYLINDER,
    "sphere": unreal.MilPlaceholderShape.SPHERE,
    "plane": unreal.MilPlaceholderShape.PLANE,
    "cone": unreal.MilPlaceholderShape.CONE,
}

# Farben der Platzhalter (Korrektur 2026-11-05 nach dem Sichttest des Benutzers: "es ist blau").
#
# Vorher trug der ganze Koerper die Fraktionsfarbe - ein Soldat war einfach ein blauer Klotz. Jetzt
# gilt: der KOERPER hat eigene Farben aus dem Satz (olivgruen, Ausruestung dunkel), und die
# FRAKTIONSFARBE erscheint nur an Teilen OHNE eigene Farbe. Das sind die Abzeichen.
#
# Warum die Fraktion sichtbar bleiben muss: in einem Echtzeitstrategiespiel muss auf einen Blick zu
# sehen sein, wer wem gehoert. Ein durchgehend olivgruener Soldat waere echter und unbrauchbar.
#
# Die Farbe gilt je FARBGRUPPE, nicht je Teil - alle Teile einer Gruppe teilen ein Material, und
# genau das macht die Gruppe billig. Gelesen wird das erste Teil der Gruppe.
# Gruppe 0 = Fraktion (keine eigene Farbe), 1 = Koerper, 2 = Ausruestung.
BODY = (0.21, 0.23, 0.15)        # Olivgruen, matt
HEAD = (0.30, 0.31, 0.23)        # Helm, etwas heller als der Koerper
GEAR = (0.09, 0.09, 0.08)        # Waffe und Gepaeck: dunkles Grau
HULL = (0.25, 0.27, 0.19)        # Fahrzeugwanne, Frontplatte, Aufbau (der Turm liest diese Gruppe)
TRACK = (0.10, 0.10, 0.09)       # Laufwerk

# -------------------------------------------------------------------- GR-M3: zusammengesetzte Teile
#
# Alle Werte sind ANTEILE der Gesamtgroesse (Einheitsrahmen): x vorwaerts, y rechts, z hoch,
# z = 0 Boden, z = 1 Oberkante. Deshalb passt ein Satz auf jede Koerperhoehe und jede Haltung -
# die Darstellung gibt nur die Gesamtgroesse, nicht einzelne Teilmasse.
#
# Budget: nicht die Zahl der Teile kostet, sondern die Zahl der Paare (Form, Farbgruppe). Je Paar
# eine Instanzkomponente und damit ein Zeichenaufruf.
#
# (Form, Mitte, Groesse, Drehung, Farbgruppe, Helligkeit, Name, eigene Farbe oder None)
SOLDIER_PARTS = [
    ("cube",   (0.0, 0.0, 0.21), (0.55, 0.55, 0.42), None, 1, 1.0, "Beine", BODY),
    ("cube",   (0.0, 0.0, 0.62), (0.70, 0.55, 0.40), None, 1, 1.0, "Rumpf", BODY),
    ("sphere", (0.05, 0.0, 0.90), (0.40, 0.40, 0.16), None, 1, 1.0, "Kopf", HEAD),
    # Fraktionsabzeichen: duenne Platte auf den Schultern, etwas breiter als der Rumpf, damit sie von
    # vorn, von der Seite und von oben zu sehen ist. KEINE eigene Farbe -> traegt die Fraktionsfarbe.
    ("cube",   (0.0, 0.0, 0.775), (0.74, 0.60, 0.055), None, 0, 1.0, "Abzeichen", None),
    ("cube",   (0.30, 0.22, 0.60), (0.75, 0.08, 0.07), None, 2, 1.0, "Waffe", GEAR),
    ("cube",   (-0.28, 0.0, 0.66), (0.25, 0.42, 0.30), None, 2, 1.0, "Gepaeck", GEAR),
]

# Fahrzeug (Korrektur 2026-11-05: "zu kistenartig"). Vorher Wanne, Aufbau und zwei Laufwerke, alles
# Quader, alles gleich gestapelt. Jetzt: flachere Wanne, SCHRAEGE FRONTPLATTE, schmalerer Aufbau -
# und der Turm ist im Actor ein ZYLINDER statt eines Wuerfels.
#
# Der Turm entsteht nicht hier, sondern je Waffenstation im Actor: er muss sich mit der Station
# drehen (SetStationYaw) und kann darum keine feste Instanz in dieser Liste sein. Seine Farbe liest
# er aus Farbgruppe 1, damit er zum Rumpf gehoert und nicht zur Fraktion.
VEHICLE_PARTS = [
    ("cube", (0.0, 0.0, 0.26), (1.0, 1.0, 0.46), None, 1, 1.0, "Wanne", HULL),
    # Schraege Front: flache Platte, nach vorn abfallend gekippt (Drehung = Pitch). Sollte sie im
    # Sichttest nach oben statt nach unten zeigen, ist nur das Vorzeichen zu tauschen.
    ("cube", (0.42, 0.0, 0.40), (0.35, 0.92, 0.10), (-35.0, 0.0, 0.0), 1, 1.0, "Frontplatte", HULL),
    ("cube", (-0.10, 0.0, 0.68), (0.52, 0.74, 0.30), None, 1, 1.05, "Aufbau", HULL),
    ("cube", (0.0, 0.44, 0.16), (0.95, 0.12, 0.32), None, 2, 1.0, "Laufwerk rechts", TRACK),
    ("cube", (0.0, -0.44, 0.16), (0.95, 0.12, 0.32), None, 2, 1.0, "Laufwerk links", TRACK),
    # Fraktionsabzeichen: Heckdeck und beide Flanken, damit die Zugehoerigkeit aus jeder Richtung zu
    # sehen ist. Alle drei liegen in derselben Gruppe und kosten zusammen EINEN Zeichenaufruf.
    ("cube", (-0.32, 0.0, 0.84), (0.16, 0.38, 0.05), None, 0, 1.0, "Abzeichen Heck", None),
    ("cube", (-0.14, 0.51, 0.42), (0.18, 0.03, 0.16), None, 0, 1.0, "Abzeichen rechts", None),
    ("cube", (-0.14, -0.51, 0.42), (0.18, 0.03, 0.16), None, 0, 1.0, "Abzeichen links", None),
]

# Baum (GR-M5): Stamm und Krone. Zwei Farbgruppen = zwei Zeichenaufrufe je Kachel, gleich wie viele Baeume.
# Die Krone aus zwei Kegeln (unten breit, oben schmal) liest sich aus der RTS-Hoehe als Nadelbaum und zeigt,
# wo der Wald dicht ist. PLATZHALTER - echte Baeume kommen als Modell in denselben Satz (Stufe 2).
TRUNK = (0.20, 0.14, 0.09)      # Rinde, dunkelbraun
CROWN = (0.08, 0.20, 0.07)      # Nadeln, dunkelgruen
TREE_PARTS = [
    ("cylinder", (0.0, 0.0, 0.18), (0.10, 0.10, 0.36), None, 1, 1.0, "Stamm", TRUNK),
    ("cone",     (0.0, 0.0, 0.50), (1.00, 1.00, 0.55), None, 2, 1.0, "Krone unten", CROWN),
    ("cone",     (0.0, 0.0, 0.78), (0.70, 0.70, 0.44), None, 2, 1.0, "Krone oben", CROWN),
]

# Laubbaum und Busch (Vegetation Stufe 2): Platzhalter, bis import_vegetation_models.py die Modelle eintraegt
LEAF = (0.10, 0.22, 0.06)
LEAF_TREE_PARTS = [
    ("cylinder", (0.0, 0.0, 0.25), (0.08, 0.08, 0.50), None, 1, 1.0, "Stamm", TRUNK),
    ("sphere",   (0.0, 0.0, 0.70), (0.90, 0.90, 0.60), None, 2, 1.0, "Krone", LEAF),
]
BUSH_PARTS = [
    ("sphere",   (0.0, 0.0, 0.45), (1.00, 1.00, 0.90), None, 2, 1.0, "Busch", LEAF),
]

PARTS = {
    "DA_Visual_Soldier": SOLDIER_PARTS,
    "DA_Visual_Vehicle": VEHICLE_PARTS,
    "DA_Visual_Tree": TREE_PARTS,
    "DA_Visual_TreeLeaf": LEAF_TREE_PARTS,
    "DA_Visual_Bush": BUSH_PARTS,
}


def make_parts(name):
    out = []
    for shape, center, size, rot, group, bright, part, own in PARTS.get(name, []):
        p = unreal.MilPlaceholderPart()
        p.set_editor_property("shape", SHAPE[shape])
        p.set_editor_property("center", unreal.Vector(center[0], center[1], center[2]))
        p.set_editor_property("size", unreal.Vector(size[0], size[1], size[2]))
        if rot:
            # unreal.Rotator(roll, pitch, yaw); unsere Tupel sind (Pitch, Yaw, Roll) wie FRotator
            p.set_editor_property("rotation", unreal.Rotator(rot[2], rot[0], rot[1]))
        p.set_editor_property("color_group", group)
        p.set_editor_property("brightness", bright)
        p.set_editor_property("part_name", part)
        # Ohne eigene Farbe traegt das Teil die Grundfarbe des Objekts, also die Fraktionsfarbe
        p.set_editor_property("use_own_color", own is not None)
        if own is not None:
            p.set_editor_property("own_color", unreal.LinearColor(own[0], own[1], own[2], 1.0))
        out.append(p)
    return out


# (Asset, Tag, Form, Groesse in cm, Farbe, Material, Anzeigename)
# Die Groessen sind die heute im Code benutzten Werte; wo der Code die Groesse je Objekt selbst
# setzt (Soldat, Fahrzeug, Bauwerk, Strasse), steht hier der sichtbare Standardfall.
SETS = [
    ("DA_Visual_Soldier", "MilSim.Visual.Soldier", "cylinder",
     (80.0, 80.0, 180.0), (0.8, 0.8, 0.8), None, "Soldat"),
    ("DA_Visual_Vehicle", "MilSim.Visual.Vehicle", "cube",
     (700.0, 330.0, 240.0), (0.6, 0.6, 0.6), None, "Fahrzeugrumpf"),
    ("DA_Visual_VehicleTurret", "MilSim.Visual.VehicleTurret", "cylinder",
     (120.0, 10.0, 10.0), (0.5, 0.5, 0.5), None, "Waffenrohr"),
    ("DA_Visual_Structure", "MilSim.Visual.Structure", "cube",
     (100.0, 100.0, 100.0), (0.7, 0.7, 0.65), None, "Bauwerk"),
    ("DA_Visual_StructurePart", "MilSim.Visual.StructurePart", "cube",
     (100.0, 100.0, 100.0), (0.7, 0.7, 0.65), None, "Gebaeudebauteil"),
    ("DA_Visual_Road", "MilSim.Visual.Road", "plane",
     (100.0, 100.0, 1.0), (0.3, 0.3, 0.3), None, "Strassenstueck"),
    ("DA_Visual_Surface", "MilSim.Visual.Surface", "plane",
     (100.0, 100.0, 1.0), (0.4, 0.5, 0.4), None, "Oberflaechenflaeche"),
    ("DA_Visual_Depot", "MilSim.Visual.Depot", "cube",
     (300.0, 200.0, 150.0), (0.55, 0.5, 0.35), None, "Nachschublager"),
    ("DA_Visual_Smoke", "MilSim.Visual.Smoke", "sphere",
     (100.0, 100.0, 100.0), (0.6, 0.6, 0.6), WATER, "Nebelballen"),
    ("DA_Visual_Impact", "MilSim.Visual.Effect.Impact", "cube",
     (100.0, 100.0, 100.0), (1.0, 0.8, 0.4), None, "Einschlagring"),
    ("DA_Visual_Explosion", "MilSim.Visual.Effect.Explosion", "sphere",
     (60.0, 60.0, 60.0), (1.0, 0.95, 0.8), None, "Explosionsball"),
    ("DA_Visual_BuildPreview", "MilSim.Visual.BuildPreview", "cube",
     (100.0, 100.0, 100.0), (0.4, 0.8, 1.0), WATER, "Bauvorschau"),
    ("DA_Visual_ControlMeasure", "MilSim.Visual.ControlMeasure", "cube",
     (100.0, 100.0, 100.0), (0.9, 0.9, 0.2), None, "Fuehrungsmittel"),
    # Baum (GR-M5): gestreut aus der Landnutzung (MilVegetationComponent), Teile siehe TREE_PARTS
    ("DA_Visual_Tree", "MilSim.Visual.Tree", "cylinder",
     (450.0, 450.0, 1200.0), (0.08, 0.20, 0.07), None, "Baum"),
    # Soldatenfiguren kniend und liegend (FM-6 Vorstufe): Platzhalter wie der Soldat, bis import_soldier_models.py
    # die Figuren eintraegt
    ("DA_Visual_SoldierKneel", "MilSim.Visual.SoldierKneel", "cylinder",
     (80.0, 80.0, 120.0), (0.8, 0.8, 0.8), None, "Soldat kniend"),
    ("DA_Visual_SoldierProne", "MilSim.Visual.SoldierProne", "cylinder",
     (80.0, 80.0, 60.0), (0.8, 0.8, 0.8), None, "Soldat liegend"),
    ("DA_Visual_TreeLeaf", "MilSim.Visual.TreeLeaf", "sphere",
     (680.0, 680.0, 1000.0), (0.10, 0.22, 0.06), None, "Laubbaum"),
    ("DA_Visual_Bush", "MilSim.Visual.Bush", "sphere",
     (240.0, 240.0, 150.0), (0.10, 0.22, 0.06), None, "Busch"),
    # Kapitel LA (LA-M4): Gras auf der Wiese, Schilf im Sumpf - Platzhalter, bis import_vegetation_models.py die Modelle eintraegt
    ("DA_Visual_Grass", "MilSim.Visual.Grass", "cone",
     (40.0, 40.0, 50.0), (0.12, 0.20, 0.05), None, "Gras"),
    ("DA_Visual_Reed", "MilSim.Visual.Reed", "cone",
     (50.0, 50.0, 180.0), (0.18, 0.19, 0.08), None, "Schilf"),
    # Kapitel ZG (ZG-M5/M6): Wiese und Feldfruechte - Platzhalter, bis import_vegetation_models.py die Modelle eintraegt
    ("DA_Visual_GrassTall", "MilSim.Visual.GrassTall", "cone",
     (50.0, 50.0, 80.0), (0.16, 0.23, 0.07), None, "Hohes Gras"),
    ("DA_Visual_Flowers", "MilSim.Visual.Flowers", "cone",
     (40.0, 40.0, 45.0), (0.3, 0.3, 0.15), None, "Wiesenblumen"),
    ("DA_Visual_Wheat", "MilSim.Visual.Wheat", "cone",
     (60.0, 60.0, 90.0), (0.44, 0.36, 0.15), None, "Getreide"),
    ("DA_Visual_Maize", "MilSim.Visual.Maize", "cone",
     (140.0, 140.0, 210.0), (0.11, 0.21, 0.05), None, "Mais"),
    ("DA_Visual_Rapeseed", "MilSim.Visual.Rapeseed", "cone",
     (60.0, 60.0, 120.0), (0.6, 0.53, 0.05), None, "Raps"),
    ("DA_Visual_Sprout", "MilSim.Visual.Sprout", "cone",
     (70.0, 70.0, 30.0), (0.11, 0.23, 0.05), None, "Junge Saat"),
    ("DA_Visual_Stubble", "MilSim.Visual.Stubble", "cone",
     (70.0, 70.0, 15.0), (0.38, 0.32, 0.17), None, "Stoppel"),
]


def soft_material(path):
    # Weiche Verweise nimmt die Python-Bruecke als geladenes Objekt an (oder None)
    if not path:
        return None
    if not eal.does_asset_exist(path.split(".")[0]):
        raise RuntimeError("Material fehlt: " + path)
    return eal.load_asset(path)


def main():
    created = []
    for name, tag_name, shape, size, color, material, display in SETS:
        asset = get_or_create(FOLDER, name, unreal.MilVisualSet)
        asset.set_editor_property("key", make_tag(tag_name))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("placeholder_shape", SHAPE[shape])
        asset.set_editor_property("placeholder_size", unreal.Vector(size[0], size[1], size[2]))
        asset.set_editor_property("placeholder_color",
                                  unreal.LinearColor(color[0], color[1], color[2], 1.0))
        asset.set_editor_property("placeholder_material", soft_material(material))
        # GR-M3: Teile nur dort, wo eine Liste vorliegt. Leer = einfacher Platzhalter wie bisher.
        asset.set_editor_property("placeholder_parts", make_parts(name))
        asset.set_editor_property("placeholder_parts_size",
                                  unreal.Vector(size[0], size[1], size[2]))
        # Bewusster Platzhaltersatz: ein fehlender Inhalt ist hier kein Mangel und wird nicht
        # gemeldet. Wird auf True gesetzt, sobald echte Modelle eingetragen sind.
        # (Saetze mit eingetragenen Modellen - Vegetation Stufe 2 - behalten ihren Anspruch)
        if not asset.get_editor_property("meshes"):
            asset.set_editor_property("content_expected", False)
        eal.save_asset(asset.get_path_name())
        created.append(asset)

    catalog = get_or_create(FOLDER, "DA_Visuals_Default", unreal.MilVisualCatalog)
    catalog.set_editor_property("sets", created)
    eal.save_asset(catalog.get_path_name())

    log("Darstellungskatalog mit {} Saetzen fertig.".format(len(created)))


main()
