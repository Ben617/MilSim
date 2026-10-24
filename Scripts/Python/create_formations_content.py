"""Legt die Inhalte des Formationskapitels von MilSim an (idempotent, docs/CONCEPT_FORMATIONS.md).

- Formationen (F-M2/F-M3/F-M4): Schuetzenreihe, Schuetzenrudel, Diamant, 360-Grad-Sicherung, Kolonne 3 x n (Block),
  Verbaende hintereinander/nebeneinander, Fahrzeuge hintereinander/nebeneinander/360 Grad/verteilt;
  vorhandene Linie/Kolonne/Keil werden als "Linie nebeneinander"/"Linie hintereinander"/"Keil" angepasst (5 m)
- Formationskatalog je Ebene (F-M1) und Standardformen (Benutzer, 2026-10-12)
- Wasser sichtbar (F-M6): halbtransparentes Platzhalter-Material M_WaterPlaceholder (Parameter Color/Opacity)

Voraussetzung: create_phase1_content.py, create_phase4_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_formations_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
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


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# (Asset, Tag, Anzeigename, Form, seitlich cm, Tiefe cm, Blickrichtung, aufloesen, Spalten, Versatz cm, Fahrzeug, nur im Stand, Hinweis)
FORMATIONS = [
    # Trupp / Gruppe (Gruppe ordnet die Soldaten beider Trupps gemeinsam)
    ("DA_Formation_Wedge", "MilSim.Formation.Wedge", "Keil", "WEDGE", 500.0, 400.0, "FRONT", True, 0, 0.0, False, False, ""),
    ("DA_Formation_Diamond", "MilSim.Formation.Diamond", "Diamant", "DIAMOND", 500.0, 500.0, "OUTWARD", True, 0, 0.0, False, False, ""),
    ("DA_Formation_Column", "MilSim.Formation.Column", "Linie hintereinander", "COLUMN", 500.0, 500.0, "FRONT", True, 0, 0.0, False, False, ""),
    ("DA_Formation_Line", "MilSim.Formation.Line", "Linie nebeneinander", "LINE", 500.0, 500.0, "FRONT", True, 0, 0.0, False, False, ""),
    ("DA_Formation_Perimeter", "MilSim.Formation.Perimeter", "360°-Sicherung", "PERIMETER", 500.0, 500.0, "OUTWARD", True, 0, 0.0, False, True, "nur im Stand"),
    ("DA_Formation_File", "MilSim.Formation.File", "Schützenreihe", "FILE", 500.0, 500.0, "SECTORS", True, 0, 100.0, False, False, ""),
    ("DA_Formation_Cluster", "MilSim.Formation.Cluster", "Schützenrudel", "CLUSTER", 600.0, 400.0, "FLANKS", True, 0, 0.0, False, False, ""),
    # Zug / Kompanie
    ("DA_Formation_FileBlock", "MilSim.Formation.FileBlock", "Kolonne (3 × n)", "FILE_BLOCK", 200.0, 300.0, "FRONT", True, 3, 0.0, False, False, ""),
    ("DA_Formation_ColumnOfUnits", "MilSim.Formation.ColumnOfUnits", "Hintereinander", "COLUMN", 2000.0, 1000.0, "FRONT", False, 0, 0.0, False, False, ""),
    ("DA_Formation_LineOfUnits", "MilSim.Formation.LineOfUnits", "Nebeneinander", "LINE", 2000.0, 1000.0, "FRONT", False, 0, 0.0, False, False, ""),
    # Fahrzeuge
    ("DA_Formation_VehColumn", "MilSim.Formation.Vehicle.Column", "Kolonne (hintereinander)", "COLUMN", 2500.0, 2500.0, "FRONT", False, 0, 0.0, True, False, ""),
    ("DA_Formation_VehLine", "MilSim.Formation.Vehicle.Line", "Gefechtsgliederung (nebeneinander)", "LINE", 5000.0, 2500.0, "FRONT", False, 0, 0.0, True, False, ""),
    ("DA_Formation_VehPerimeter", "MilSim.Formation.Vehicle.Perimeter", "360°-Sicherung", "PERIMETER", 3000.0, 3000.0, "OUTWARD", False, 0, 0.0, True, True, "nur im Stand"),
    ("DA_Formation_VehDispersed", "MilSim.Formation.Vehicle.Dispersed", "Verteilte Aufstellung", "DISPERSED", 7500.0, 7500.0, "FRONT", False, 0, 1250.0, True, True, "nur im Stand"),
]

INFANTRY_TRUPP = ["Wedge", "Diamond", "Column", "Line", "Perimeter"]
# Gruppen mit Truppen darunter brauchen auch die Formen, die Unterverbaende beisammen lassen
INFANTRY_SQUAD = ["File", "Cluster", "Column", "Line", "Perimeter", "ColumnOfUnits", "LineOfUnits"]
PLATOON = ["FileBlock", "ColumnOfUnits", "LineOfUnits"]
HIGHER = ["ColumnOfUnits", "LineOfUnits"]
VEHICLES = ["Vehicle.Column", "Vehicle.Line", "Vehicle.Perimeter", "Vehicle.Dispersed"]

# (Ebene, Katalog, Standardform)
ECHELONS = [
    ("DA_Echelon_Fireteam", INFANTRY_TRUPP, "Wedge"),
    ("DA_Echelon_Squad", INFANTRY_SQUAD, "File"),
    ("DA_Echelon_Platoon", PLATOON, "LineOfUnits"),
    ("DA_Echelon_Company", HIGHER, "LineOfUnits"),
    ("DA_Echelon_Battalion", HIGHER, "LineOfUnits"),
    ("DA_Echelon_Brigade", HIGHER, "LineOfUnits"),
    ("DA_Echelon_Division", HIGHER, "LineOfUnits"),
    ("DA_Echelon_Army", HIGHER, "LineOfUnits"),
]


def create_formations():
    for (name, tag, display, shape, spacing, depth, facing, flatten, columns, jitter, vehicle, stationary, hint) in FORMATIONS:
        asset = get_or_create(DATA_ROOT + "/Formations", name, unreal.MilFormationDefinition)
        asset.set_editor_property("formation_tag", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        params = unreal.MilFormationParams()
        params.set_editor_property("shape", getattr(unreal.MilFormationShape, shape))
        params.set_editor_property("spacing", spacing)
        params.set_editor_property("depth_spacing", depth)
        params.set_editor_property("facing", getattr(unreal.MilFormationFacing, facing))
        params.set_editor_property("flatten_subunits", flatten)
        params.set_editor_property("columns", columns)
        params.set_editor_property("jitter", jitter)
        asset.set_editor_property("params", params)
        asset.set_editor_property("vehicle_formation", vehicle)
        asset.set_editor_property("stationary_only", stationary)
        asset.set_editor_property("moving_formation", unreal.GameplayTag())  # leer = Ebenenstandard
        asset.set_editor_property("hint", unreal.Text(hint))
        save(asset)


def tags(names):
    return [make_tag("MilSim.Formation." + n) for n in names]


def configure_echelons():
    for name, catalog, default in ECHELONS:
        asset = load(DATA_ROOT + "/Echelons/" + name)
        asset.set_editor_property("allowed_formations", tags(catalog))
        asset.set_editor_property("default_formation", make_tag("MilSim.Formation." + default))
        asset.set_editor_property("allowed_vehicle_formations", tags(VEHICLES))
        asset.set_editor_property("default_vehicle_formation", make_tag("MilSim.Formation.Vehicle.Column"))
        save(asset)


def create_water_material():
    path = "/Game/MilSim/Materials/M_WaterPlaceholder"
    if eal.does_asset_exist(path):
        log("Vorhanden: " + path)
        return
    mel = unreal.MaterialEditingLibrary
    material = asset_tools.create_asset("M_WaterPlaceholder", "/Game/MilSim/Materials", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.05, 0.25, 0.6, 1.0))
    opacity = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -400, 250)
    opacity.set_editor_property("parameter_name", "Opacity")
    opacity.set_editor_property("default_value", 0.6)
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(material)
    save(material)
    log("Erzeuge " + path)


def main():
    create_water_material()
    create_formations()
    configure_echelons()
    log("Formationskapitel-Inhalte fertig.")


main()
