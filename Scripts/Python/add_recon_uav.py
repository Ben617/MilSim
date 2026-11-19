"""Kapitel AU (AU-M5): Drohnentrupp der Aufklaerung anlegen und dem Spaehzug zuweisen.

Gezielter Eingriff wie add_engineer_truck.py (kein Neulauf aller Gliederungen). Idempotent. Aendert genau zwei Assets:
- DA_Org_TeamReconUAV (neu): Truppfuehrer und Bediener mit einer Kleindrohne (DA_Vehicle_SmallUAV), Gattung Aufklaerung.
- DA_Org_AufklZgBtl (Spaehzug): ein Drohnentrupp zusaetzlich zu den drei Spaehtrupps.
Aufklaerungskompanie und -bataillon bestehen aus Spaehzuegen und erben ihn. Die nationalen Gliederungen
(Data/Real/organizations.csv) entstehen danach mit import_real_data.py neu.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_recon_uav.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
DATA = "/Game/MilSim/Data/"
ORGS = DATA + "Organizations/"
TEAM = ORGS + "DA_Org_TeamReconUAV"
PLATOON = ORGS + "DA_Org_AufklZgBtl"


def log(msg):
    unreal.log("[MilSim] " + msg)


def tag(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(t):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return t


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + path)
    return asset


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def main():
    if not eal.does_asset_exist(TEAM):
        eal.duplicate_asset(ORGS + "DA_Org_Fireteam", TEAM)
    team = load(TEAM)
    team.set_editor_property("display_name", unreal.Text("Drohnentrupp (Aufklaerung)"))
    team.set_editor_property("short_name", "DrohnTrpAufkl")
    team.set_editor_property("branch", tag("MilSim.Branch.Recon"))
    team.set_editor_property("catalog", False)
    team.set_editor_property("description", unreal.Text("Truppfuehrer und Bediener mit Kleindrohne (AU-M5)."))
    leader = unreal.MilOrgTemplateUnitSlot()
    leader.set_editor_property("unit", load(DATA + "Units/DA_Unit_Leader"))
    leader.set_editor_property("role", tag("MilSim.Role.Leader"))
    leader.set_editor_property("count", 1)
    leader.set_editor_property("is_commander", True)
    operator = unreal.MilOrgTemplateUnitSlot()
    operator.set_editor_property("unit", load(DATA + "Units/DA_Unit_Rifleman"))
    operator.set_editor_property("role", tag("MilSim.Role.Rifleman"))
    operator.set_editor_property("count", 1)
    team.set_editor_property("units", [leader, operator])
    team.set_editor_property("children", [])
    drone = unreal.MilOrgTemplateVehicleSlot()
    drone.set_editor_property("vehicle", load(DATA + "Vehicles/DA_Vehicle_SmallUAV"))
    drone.set_editor_property("count", 1)
    team.set_editor_property("vehicles", [drone])
    save(team)
    log("Drohnentrupp Aufklaerung angelegt")

    platoon = load(PLATOON)
    children = list(platoon.get_editor_property("children"))
    if not any(c.get_editor_property("template") == team for c in children):
        child = unreal.MilOrgTemplateChild()
        child.set_editor_property("template", team)
        child.set_editor_property("count", 1)
        if children:
            child.set_editor_property("doctrine_role", children[0].get_editor_property("doctrine_role"))
        children.append(child)
        platoon.set_editor_property("children", children)
        save(platoon)
        log("Spaehzug: Drohnentrupp ergaenzt")
    else:
        log("Spaehzug hat den Drohnentrupp schon")


main()
