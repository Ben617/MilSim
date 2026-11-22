"""Kapitel ND (ND-M7): allgemeine Gliederungen der Luftwaffe.

Idempotent, gezielter Eingriff wie add_nd_m6_orgs.py. Gliederung und Staerke eigene Ableitung, ungeprueft:
- Kampfflugzeuge, Jagdbomber, Erdkampf (Fighter, Bomber, GroundAttack): Rotte (2), Schwarm (4), Staffel (12 Flugzeuge).
  Sie werden NICHT aufgestellt: Beim Aufbau fuellen sie den Luftvorrat ihrer Seite (UMilOrgTemplate.AirSupportLoadout;
  Kampfflugzeuge sind bis Phase 7 abstrakt, CONCEPT_AIR.md Paragraph 9). Je Flugzeug ein Einsatz.
  Jagdschutz (Beladung Jagdschutz, 300 s), Jagdbomber (Abriegelung, einmal wirken), Erdkampf (Erdkampf, 120 s).
- Objektschutz (AirBaseDefense): Gruppe (8 Mann, 2 leichte Fahrzeuge), Zug (3 Gruppen), Kompanie (3 Zuege).
- Flugabwehrraketen (AirForceAirDefense): Startgeraet-Trupp, Feuereinheit (Feuerleitung und 3 Startgeraete),
  Staffel (Feuerleitung und 8 Startgeraete).
Alle mit Teilstreitkraft Luftwaffe (Service AirForce). Danach import_real_data.py fuer die deutschen Fassungen.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nd_m7_orgs.py" -unattended -nopause -nosplash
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


def org(name, base, display, short, branch, echelon, units=(), vehicles=(), children=(), catalog=True, faction="Blue", description="",
        service="AirForce", air=None):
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
    t.set_editor_property("service", tag("MilSim.Service." + service))
    # Luftunterstuetzung (ND-M7): (Beladung, Einsaetze je Flugzeug, Verweildauer s, Jagdschutz) - None = normal aufgestellt
    if air:
        loadout, missions, station, patrol = air
        t.set_editor_property("air_support_loadout", load(DATA + "AirMunitions/" + loadout))
        t.set_editor_property("air_support_missions_per_aircraft", missions)
        t.set_editor_property("air_support_station_seconds", station)
        t.set_editor_property("air_patrol", patrol)
    else:
        t.set_editor_property("air_support_loadout", None)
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


def crew(name, base, display, short, branch, echelon):
    """Vorhandene Besatzung (Soldaten und Fahrzeug) als Luftwaffen-Fassung kopieren."""
    path = ORGS + name
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(ORGS + base, path)
    t = load(path)
    t.set_editor_property("display_name", unreal.Text(display))
    t.set_editor_property("short_name", short)
    t.set_editor_property("branch", tag("MilSim.Branch." + branch))
    t.set_editor_property("echelon", tag("MilSim.Echelon." + echelon))
    t.set_editor_property("service", tag("MilSim.Service.AirForce"))
    t.set_editor_property("catalog", True)
    t.set_editor_property("catalog_faction", tag("MilSim.Faction.Blue"))
    t.set_editor_property("description", unreal.Text(display + " (ND-M7)"))
    save(t)
    log("Gliederung {} ({})".format(name, display))


def aircraft(prefix, display, branch, vehicle, air):
    note = " (ND-M7) - nicht aufgestellt, sondern Luftvorrat der Seite: je Flugzeug ein Einsatz"
    org("DA_Org_{}Rotte".format(prefix), "DA_Org_Fireteam", display + "-Rotte", prefix + "Rotte", branch, "Fireteam",
        vehicles=[(vehicle, 2)], air=air, description=display + "-Rotte: 2 Flugzeuge" + note)
    org("DA_Org_{}Schwarm".format(prefix), "DA_Org_Squad", display + "-Schwarm", prefix + "Schwarm", branch, "Squad",
        children=[("DA_Org_{}Rotte".format(prefix), 2)], air=air, description=display + "-Schwarm: 4 Flugzeuge" + note)
    org("DA_Org_{}Staffel".format(prefix), "DA_Org_Company", display + "-Staffel", prefix + "Staffel", branch, "Company",
        children=[("DA_Org_{}Schwarm".format(prefix), 3)], air=air, description=display + "-Staffel: 12 Flugzeuge" + note)


def air_base_defense():
    L, R, M, AT, S = "DA_Unit_Leader", "DA_Unit_Rifleman", "DA_Unit_MachineGunner", "DA_Unit_AntiTank", "DA_Unit_Sniper"
    note = " (ND-M7) - Gliederung eigene Ableitung, ungeprueft"
    org("DA_Org_ObjSchGrp", "DA_Org_Squad", "Objektschutzgruppe", "ObjSchGrp", "AirBaseDefense", "Squad",
        units=[(L, "Leader", 1, True), (M, "MachineGunner", 1, False), (AT, "AntiTank", 1, False), (S, "Sniper", 1, False),
               (R, "Rifleman", 4, False)],
        vehicles=[("DA_Vehicle_Jeep", 2)], description="Objektschutzgruppe" + note)
    org("DA_Org_ObjSchZg", "DA_Org_Platoon", "Objektschutzzug", "ObjSchZg", "AirBaseDefense", "Platoon",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_ObjSchGrp", 3)], description="Objektschutzzug" + note)
    org("DA_Org_ObjSchKp", "DA_Org_Company", "Objektschutzkompanie", "ObjSchKp", "AirBaseDefense", "Company",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_ObjSchZg", 3)], description="Objektschutzkompanie" + note)


def air_defense():
    crew("DA_Org_LwSAMLauncherCrew", "DA_Org_SAMLauncherCrew", "Startgeraet Flugabwehrraketen", "FlaRakStG", "AirForceAirDefense", "Fireteam")
    crew("DA_Org_LwSAMCommandCrew", "DA_Org_SAMCommandCrew", "Feuerleitung Flugabwehrraketen", "FlaRakFeLt", "AirForceAirDefense", "Fireteam")
    note = " (ND-M7) - Gliederung eigene Ableitung, ungeprueft"
    org("DA_Org_LwSAMFireUnit", "DA_Org_Platoon", "Flugabwehrraketen-Feuereinheit", "FlaRakFeEh", "AirForceAirDefense", "Platoon",
        children=[("DA_Org_LwSAMCommandCrew", 1), ("DA_Org_LwSAMLauncherCrew", 3)], description="Feuereinheit: Feuerleitung und 3 Startgeraete" + note)
    org("DA_Org_LwSAMSquadron", "DA_Org_Company", "Flugabwehrraketenstaffel", "FlaRakStff", "AirForceAirDefense", "Company",
        children=[("DA_Org_LwSAMCommandCrew", 1), ("DA_Org_LwSAMLauncherCrew", 8)], description="Staffel: Feuerleitung und 8 Startgeraete" + note)


def main():
    aircraft("Jagd", "Jagdflugzeug", "Fighter", "DA_Vehicle_Fighter", ("DA_AirLoadout_AirPatrol", 1, 300.0, True))
    aircraft("JaBo", "Jagdbomber", "Bomber", "DA_Vehicle_TacticalBomber", ("DA_AirLoadout_Interdiction", 1, 0.0, False))
    aircraft("Erdk", "Erdkampfflugzeug", "GroundAttack", "DA_Vehicle_CAS", ("DA_AirLoadout_GroundAttack", 1, 120.0, False))
    air_base_defense()
    air_defense()


main()
