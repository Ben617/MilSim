"""Legt die Phase-4-Inhalte von MilSim an (idempotent).

- Organisations-Templates Kompanie (Fuehrer + 3 Zuege, 85 Soldaten) und Bataillon (Fuehrer + 3 Kompanien, 256 Soldaten)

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


def main():
    rifleman = load(DATA_ROOT + "/Units/DA_Unit_Rifleman")
    platoon = load(DATA_ROOT + "/Organizations/DA_Org_Platoon")
    leader = "MilSim.Role.Leader"
    company = create_template("DA_Org_Company", "MilSim.Echelon.Company", "Kompanie",
                              [unit_slot(rifleman, leader, 1, True)], [child(platoon, 3)])
    create_template("DA_Org_Battalion", "MilSim.Echelon.Battalion", "Bataillon",
                    [unit_slot(rifleman, leader, 1, True)], [child(company, 3)])
    log("Fertig.")


main()
