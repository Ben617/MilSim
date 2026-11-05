"""Legt die Darstellungssaetze und den Darstellungskatalog an (idempotent, GR-M1/GR-M2).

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
}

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
    # Baum: es gibt heute keine Vegetationsdarstellung. Der Satz steht schon bereit, damit GR-M5
    # nur noch Inhalte eintragen muss.
    ("DA_Visual_Tree", "MilSim.Visual.Tree", "cylinder",
     (300.0, 300.0, 900.0), (0.2, 0.4, 0.15), None, "Baum (noch unbenutzt)"),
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
        # Bewusster Platzhaltersatz: ein fehlender Inhalt ist hier kein Mangel und wird nicht
        # gemeldet. Wird auf True gesetzt, sobald echte Modelle eingetragen sind.
        asset.set_editor_property("content_expected", False)
        eal.save_asset(asset.get_path_name())
        created.append(asset)

    catalog = get_or_create(FOLDER, "DA_Visuals_Default", unreal.MilVisualCatalog)
    catalog.set_editor_property("sets", created)
    eal.save_asset(catalog.get_path_name())

    log("Darstellungskatalog mit {} Saetzen fertig.".format(len(created)))


main()
