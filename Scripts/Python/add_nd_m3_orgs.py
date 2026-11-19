"""Kapitel ND (ND-M3): allgemeine Gliederungen der Fernspaeher.

Idempotent, gezielter Eingriff wie add_nd_m2_orgs.py. Legt an bzw. aktualisiert (Gattung LongRangeRecon):
- DA_Org_FernspTrp: Truppfuehrer, Funker, Scharfschuetze, zwei Schuetzen, zu Fuss (Einsatz ueber Hubschrauber).
- DA_Org_FernspZg: Zugtrupp und vier Fernspaehtrupps.
- DA_Org_FernspKp: Kompanietrupp, drei Zuege, Drohnentrupp der Aufklaerung.
Gliederung und Staerke eigene Ableitung, ungeprueft. Danach import_real_data.py fuer die deutschen Fassungen.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nd_m3_orgs.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
DATA = "/Game/MilSim/Data/"
ORGS = DATA + "Organizations/"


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


def org(name, base, display, short, branch, echelon, units=(), vehicles=(), children=(), catalog=True, faction="Blue", role="Maneuver", description=""):
    path = ORGS + name
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(ORGS + base, path)
    t = load(path)
    t.set_editor_property("display_name", unreal.Text(display))
    t.set_editor_property("short_name", short)
    t.set_editor_property("branch", tag("MilSim.Branch." + branch))
    t.set_editor_property("echelon", tag("MilSim.Echelon." + echelon))
    t.set_editor_property("description", unreal.Text(description))
    t.set_editor_property("catalog", catalog)
    t.set_editor_property("catalog_faction", tag("MilSim.Faction." + faction) if catalog else unreal.GameplayTag())
    slots = []
    for unit, role_name, count, commander in units:
        s = unreal.MilOrgTemplateUnitSlot()
        s.set_editor_property("unit", load(DATA + "Units/" + unit))
        s.set_editor_property("role", tag("MilSim.Role." + role_name))
        s.set_editor_property("count", count)
        s.set_editor_property("is_commander", commander)
        slots.append(s)
    t.set_editor_property("units", slots)
    vslots = []
    for vehicle, count in vehicles:
        s = unreal.MilOrgTemplateVehicleSlot()
        s.set_editor_property("vehicle", load(DATA + "Vehicles/" + vehicle))
        s.set_editor_property("count", count)
        vslots.append(s)
    t.set_editor_property("vehicles", vslots)
    cslots = []
    for child, count in children:
        c = unreal.MilOrgTemplateChild()
        c.set_editor_property("template", load(ORGS + child))
        c.set_editor_property("count", count)
        cslots.append(c)
    t.set_editor_property("children", cslots)
    save(t)
    log("Gliederung {} ({})".format(name, display))
    return t


def main():
    org("DA_Org_FernspTrp", "DA_Org_Fireteam", "Fernspaehtrupp", "FernspTrp", "LongRangeRecon", "Fireteam", catalog=True,
        units=[("DA_Unit_Leader", "Leader", 1, True), ("DA_Unit_Radio", "Radio", 1, False),
               ("DA_Unit_Sniper", "Sniper", 1, False), ("DA_Unit_Rifleman", "Rifleman", 2, False)],
        description="Fernspaehtrupp: fuenf Soldaten zu Fuss, tief im gegnerischen Raum, meldet (ND-M3).")
    org("DA_Org_FernspZg", "DA_Org_Platoon", "Fernspaehzug", "FernspZg", "LongRangeRecon", "Platoon",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_FernspTrp", 4)],
        description="Fernspaehzug: Zugtrupp und vier Fernspaehtrupps (ND-M3).")
    org("DA_Org_FernspKp", "DA_Org_Company", "Fernspaehkompanie", "FernspKp", "LongRangeRecon", "Company",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_FernspZg", 3), ("DA_Org_TeamReconUAV", 1)],
        description="Fernspaehkompanie: Kompanietrupp, drei Zuege, Drohnentrupp (ND-M3).")


main()
