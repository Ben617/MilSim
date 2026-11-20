"""Kapitel ND (ND-M5): allgemeine Gliederungen der Spezialkraefte und "sonstigen" Gattungen.

Idempotent, gezielter Eingriff wie add_nd_m3_orgs.py. Gliederung und Staerke eigene Ableitung, ungeprueft:
- Spezialkraefte (SpecialForces): Kommandotrupp (6 Mann, Spezialkraefte-Fahrzeug), -zug (4 Trupps), -kompanie (3 Zuege).
- EGB: Gruppe (8 Mann, leichtes Fahrzeug), Zug (3 Gruppen), Kompanie (3 Zuege).
- ABC-Abwehr (CBRN): Truppe (4 Mann im Spuerpanzer), Zug (3 Trupps), Kompanie (2 Zuege). PLATZHALTER: keine ABC-Wirkung.
- Psychologische Kriegsfuehrung (PsyOps): Trupp (3 Mann, Lkw), Zug (2 Trupps). PLATZHALTER: keine Wirkung.
- Elektronische Kampffuehrung (ElectronicWarfare): Trupp (3 Mann, ELOKA-Fahrzeug), Zug (2 Trupps). PLATZHALTER.
Danach import_real_data.py fuer die deutschen Fassungen.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nd_m5_orgs.py" -unattended -nopause -nosplash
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


def trio(prefix, display, branch, team, team_units, team_vehicles, team_echelon, platoon_count, company_count=None, plh=""):
    org("DA_Org_{}Trp".format(prefix) if team_echelon == "Fireteam" else "DA_Org_{}Grp".format(prefix),
        "DA_Org_Fireteam" if team_echelon == "Fireteam" else "DA_Org_Squad", team, "{}{}".format(prefix, "Trp" if team_echelon == "Fireteam" else "Grp"),
        branch, team_echelon, units=team_units, vehicles=team_vehicles,
        description="{} (ND-M5){}".format(team, plh))
    base = "DA_Org_{}{}".format(prefix, "Trp" if team_echelon == "Fireteam" else "Grp")
    org("DA_Org_{}Zg".format(prefix), "DA_Org_Platoon", (display + "Zug" if display.endswith("-") else display + "zug"), "{}Zg".format(prefix), branch, "Platoon",
        children=[("DA_Org_CommandTeam", 1), (base, platoon_count)],
        description="{} (ND-M5){}".format(display + "Zug" if display.endswith("-") else display + "zug", plh))
    if company_count:
        org("DA_Org_{}Kp".format(prefix), "DA_Org_Company", (display + "Kompanie" if display.endswith("-") else display + "kompanie"), "{}Kp".format(prefix), branch, "Company",
            children=[("DA_Org_CommandTeam", 1), ("DA_Org_{}Zg".format(prefix), company_count)],
            description="{} (ND-M5){}".format(display + "Kompanie" if display.endswith("-") else display + "kompanie", plh))


def main():
    L, R, M, S, D, MD = "DA_Unit_Leader", "DA_Unit_Rifleman", "DA_Unit_MachineGunner", "DA_Unit_Sniper", "DA_Unit_Driver", "DA_Unit_Medic"
    trio("Kdo", "Kommando", "SpecialForces", "Kommandotrupp",
         [(L, "Leader", 1, True), (S, "Sniper", 1, False), (M, "MachineGunner", 1, False), (MD, "Medic", 1, False),
          ("DA_Unit_Radio", "Radio", 1, False), (R, "Rifleman", 1, False)], [("DA_Vehicle_SpecialForces", 1)], "Fireteam", 4, 3)
    trio("EGB", "EGB-", "EGB", "EGB-Gruppe",
         [(L, "Leader", 1, True), (M, "MachineGunner", 1, False), (S, "Sniper", 1, False), ("DA_Unit_AntiTank", "AntiTank", 1, False),
          (R, "Rifleman", 4, False)], [("DA_Vehicle_Jeep", 2)], "Squad", 3, 3)
    trio("ABC", "ABC-Abwehr", "CBRN", "ABC-Abwehrtrupp",
         [(L, "Leader", 1, True), (D, "Driver", 1, False), (R, "Rifleman", 2, False)], [("DA_Vehicle_APC", 1)], "Fireteam", 3, 2,
         " - PLATZHALTER: keine ABC-Wirkung")
    trio("PsyOps", "PsyOps-", "PsyOps", "Trupp Psychologische Kriegsfuehrung",
         [(L, "Leader", 1, True), (D, "Driver", 1, False), ("DA_Unit_Radio", "Radio", 1, False)], [("DA_Vehicle_Truck", 1)], "Fireteam", 2, None,
         " - PLATZHALTER: keine Wirkung")
    trio("EloKa", "EloKa-", "ElectronicWarfare", "Trupp Elektronische Kampffuehrung",
         [(L, "Leader", 1, True), (D, "Driver", 1, False), ("DA_Unit_Radio", "Radio", 1, False)], [("DA_Vehicle_EW", 1)], "Fireteam", 2, None,
         " - PLATZHALTER: eigene Wirkung nur die des ELOKA-Fahrzeugs")


main()
