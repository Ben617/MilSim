"""Legt die Inhalte des Kapitels D Kommandostrukturen an (idempotent). PLATZHALTER-Doktrinen.

- D-M2: Kompanie greift mit zwei Zuegen an, Reserve folgt; verteidigt mit zwei Abschnitten und Reserve. Ebenso Bataillon (Kompanien)
  und Brigade (Bataillone); Template Brigade (3 Bataillone).
- D-M3: Bereitstellen (nebeneinander im Verfuegungsraum), Sichern (Posten nebeneinander), Verzoegern (zwei Linien, Reserve dahinter)
  fuer Zug bis Brigade.

Voraussetzung: create_phase4_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_command_content.py" -unattended -nopause -nosplash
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


def make_tags(names):
    container = unreal.GameplayTagContainer()
    for name in names:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(name))
        if result is not None:
            container = result
    return container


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


def task(role, count, order_type, required):
    t = unreal.MilDoctrineTask()
    t.set_editor_property("role", getattr(unreal.MilTaskRole, role))
    t.set_editor_property("count", count)
    t.set_editor_property("order_type", make_tag(order_type))
    t.set_editor_property("required", required)
    return t


A, D, M = "MilSim.Command.Assault", "MilSim.Command.Defend", "MilSim.Command.Move"
AS, SE, DL = "MilSim.Command.Assembly", "MilSim.Command.Secure", "MilSim.Command.Delay"
# (Asset, Auftrag, Ebene, Aufgaben, seitlicher Abstand cm, Reserveabstand cm)
DOCTRINES = [
    ("DA_Doctrine_Assault_Company", A, "MilSim.Echelon.Company", [("MANEUVER", 2, A, True), ("RESERVE", -1, M, False)], 6000.0, 15000.0),
    ("DA_Doctrine_Defend_Company", D, "MilSim.Echelon.Company", [("SECTOR", 2, D, True), ("RESERVE", -1, M, False)], 6000.0, 10000.0),
    ("DA_Doctrine_Assault_Battalion", A, "MilSim.Echelon.Battalion", [("MANEUVER", 2, A, True), ("RESERVE", -1, M, False)], 20000.0, 40000.0),
    ("DA_Doctrine_Defend_Battalion", D, "MilSim.Echelon.Battalion", [("SECTOR", 2, D, True), ("RESERVE", -1, M, False)], 20000.0, 30000.0),
    ("DA_Doctrine_Assault_Brigade", A, "MilSim.Echelon.Brigade", [("MANEUVER", 2, A, True), ("RESERVE", -1, M, False)], 60000.0, 100000.0),
    ("DA_Doctrine_Defend_Brigade", D, "MilSim.Echelon.Brigade", [("SECTOR", 2, D, True), ("RESERVE", -1, M, False)], 60000.0, 80000.0),
]
for level, spacing, reserve in [("Platoon", 2500.0, 5000.0), ("Company", 6000.0, 10000.0), ("Battalion", 20000.0, 30000.0), ("Brigade", 60000.0, 80000.0)]:
    echelon = "MilSim.Echelon." + level
    DOCTRINES.append(("DA_Doctrine_Assembly_" + level, AS, echelon, [("SECTOR", -1, AS, True)], spacing * 0.6, reserve))
    DOCTRINES.append(("DA_Doctrine_Secure_" + level, SE, echelon, [("SECTOR", -1, SE, True)], spacing * 1.5, reserve))
    DOCTRINES.append(("DA_Doctrine_Delay_" + level, DL, echelon, [("SECTOR", 2, DL, True), ("RESERVE", -1, DL, False)], spacing, reserve))


def create_doctrines():
    for name, order, echelon, tasks, spacing, reserve in DOCTRINES:
        asset = get_or_create(DATA_ROOT + "/Doctrines", name, unreal.MilDoctrineDefinition)
        asset.set_editor_property("order_type", make_tag(order))
        asset.set_editor_property("echelons", make_tags([echelon]))
        asset.set_editor_property("tasks", [task(*t) for t in tasks])
        asset.set_editor_property("lateral_spacing", spacing)
        asset.set_editor_property("reserve_distance", reserve)
        save(asset)
        log("Doktrin {}".format(name))


def create_brigade():
    battalion = eal.load_asset(DATA_ROOT + "/Organizations/DA_Org_Battalion")
    asset = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_Brigade", unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", make_tag("MilSim.Echelon.Brigade"))
    asset.set_editor_property("display_name", unreal.Text("Brigade"))
    asset.set_editor_property("units", battalion.get_editor_property("units"))
    child = unreal.MilOrgTemplateChild()
    child.set_editor_property("template", battalion)
    child.set_editor_property("count", 3)
    asset.set_editor_property("children", [child])
    save(asset)


def main():
    create_doctrines()
    create_brigade()
    log("Kapitel D: Inhalte angelegt.")


main()
