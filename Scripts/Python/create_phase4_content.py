"""Legt die Phase-4-Inhalte von MilSim an (idempotent).

- Organisations-Templates Kompanie (Fuehrer + 3 Zuege, 85 Soldaten) und Bataillon (Fuehrer + 3 Kompanien, 256 Soldaten)
- Formationen Staffel links/rechts und Doppelkolonne (P4-M3; Tags in DefaultGameplayTags.ini, Liste in DefaultGame.ini)
- Doktrinen fuer Befehlsketten (P4-M5): Angriff und Verteidigung je fuer Zug und Kompanie (Liste in DefaultGame.ini)

Voraussetzung: create_phase1_content.py wurde ausgefuehrt (Ebenen, Einheiten, Zug-Template).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase4_content.py" -unattended -nopause -nosplash
Bestehende Templates werden mit den Werten unten ueberschrieben.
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
        raise RuntimeError("Asset fehlt (zuerst create_phase1_content.py ausfuehren): " + path)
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


def unit_slot(unit, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def child(template, count):
    entry = unreal.MilOrgTemplateChild()
    entry.set_editor_property("template", template)
    entry.set_editor_property("count", count)
    return entry


def create_template(name, echelon, display, units, children):
    asset = get_or_create(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", make_tag(echelon))
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("units", units)
    asset.set_editor_property("children", children)
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + name)
    return asset


# (Asset-Name, Tag, Anzeigename, Form, seitlicher Abstand, Tiefenabstand) - Ziffernblock 5..7 (Reihenfolge in DefaultGame.ini)
FORMATIONS = [
    ("DA_Formation_EchelonLeft", "MilSim.Formation.EchelonLeft", "Staffel links", "ECHELON_LEFT", 400.0, 300.0),
    ("DA_Formation_EchelonRight", "MilSim.Formation.EchelonRight", "Staffel rechts", "ECHELON_RIGHT", 400.0, 300.0),
    ("DA_Formation_DoubleColumn", "MilSim.Formation.DoubleColumn", "Doppelkolonne", "DOUBLE_COLUMN", 400.0, 400.0),
]


def create_formations():
    for asset_name, tag, display, shape, spacing, depth in FORMATIONS:
        asset = get_or_create(DATA_ROOT + "/Formations", asset_name, unreal.MilFormationDefinition)
        asset.set_editor_property("formation_tag", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        params = unreal.MilFormationParams()
        params.set_editor_property("shape", getattr(unreal.MilFormationShape, shape))
        params.set_editor_property("spacing", spacing)
        params.set_editor_property("depth_spacing", depth)
        asset.set_editor_property("params", params)
        asset.set_editor_property("contact_spacing_factor", 1.5)
        if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError("Speichern fehlgeschlagen: " + asset_name)


def doctrine_task(role, count, order_type, required):
    task = unreal.MilDoctrineTask()
    task.set_editor_property("role", getattr(unreal.MilTaskRole, role))
    task.set_editor_property("count", count)
    task.set_editor_property("order_type", make_tag(order_type))
    task.set_editor_property("required", required)
    return task


def make_tags(names):
    container = unreal.GameplayTagContainer()
    for name in names:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(name))
        if result is not None:
            container = result
    return container


# (Asset-Name, Auftragstyp, Ebene, Aufgaben, seitlicher Abstand) - PLATZHALTER-Doktrinen
DOCTRINES = [
    ("DA_Doctrine_Assault_Platoon", "MilSim.Command.Assault", "MilSim.Echelon.Platoon",
     [("SUPPORT_BY_FIRE", 1, "MilSim.Command.Defend", False), ("MANEUVER", -1, "MilSim.Command.Assault", True)], 2500.0),
    ("DA_Doctrine_Assault_Company", "MilSim.Command.Assault", "MilSim.Echelon.Company",
     [("SUPPORT_BY_FIRE", 1, "MilSim.Command.Defend", False), ("MANEUVER", -1, "MilSim.Command.Assault", True)], 6000.0),
    ("DA_Doctrine_Defend_Platoon", "MilSim.Command.Defend", "MilSim.Echelon.Platoon",
     [("SECTOR", -1, "MilSim.Command.Defend", True)], 2500.0),
    ("DA_Doctrine_Defend_Company", "MilSim.Command.Defend", "MilSim.Echelon.Company",
     [("SECTOR", -1, "MilSim.Command.Defend", True)], 6000.0),
]


def create_doctrines():
    for asset_name, order_type, echelon, tasks, spacing in DOCTRINES:
        asset = get_or_create(DATA_ROOT + "/Doctrines", asset_name, unreal.MilDoctrineDefinition)
        asset.set_editor_property("order_type", make_tag(order_type))
        asset.set_editor_property("echelons", make_tags([echelon]))
        asset.set_editor_property("tasks", [doctrine_task(*t) for t in tasks])
        asset.set_editor_property("lateral_spacing", spacing)
        if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError("Speichern fehlgeschlagen: " + asset_name)


def main():
    create_formations()
    create_doctrines()
    rifleman = load(DATA_ROOT + "/Units/DA_Unit_Rifleman")
    platoon = load(DATA_ROOT + "/Organizations/DA_Org_Platoon")
    leader = "MilSim.Role.Leader"
    company = create_template("DA_Org_Company", "MilSim.Echelon.Company", "Kompanie",
                              [unit_slot(rifleman, leader, 1, True)], [child(platoon, 3)])
    create_template("DA_Org_Battalion", "MilSim.Echelon.Battalion", "Bataillon",
                    [unit_slot(rifleman, leader, 1, True)], [child(company, 3)])
    log("Fertig.")


main()
