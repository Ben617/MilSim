"""Kapitel NV (NV-M1/NV-M2, 2026-12-06): allgemeine Gliederungen der Luftverteidigung.

Idempotent wie add_nd_m7_orgs.py. Gliederung und Staerke eigene Ableitung, ungeprueft:
- Heeresflugabwehr (AirDefense, Heer): Fliegerfausttrupp (Fuehrer, 2 Schuetzen, Gelaendewagen Humvee-Klasse), Fliegerfaustzug
  (Fuehrungstrupp, 4 Trupps), Flugabwehrraketenbatterie mit eigenstaendigen Systemen (Fuehrung, Feuerleitung/Radar,
  2 Zuege zu je 2 Fahrzeugen), Feuereinheit mit abgesetzten Startgeraeten (Feuerleitung, 3 Startgeraete), Batterie aus
  2 Feuereinheiten, Flugabwehrbataillon (Fuehrung, Suchradar, 3 Batterien, Fliegerfaustzug).
- Luftwaffe (AirForceAirDefense): Flugabwehrraketenbataillon bzw. -gruppe (Fuehrung, Fruehwarnradar, 3 Staffeln).
Nationale Fassungen entstehen in Data/Real/organizations.csv (Spalte replace, Kapitel NV) aus Scripts/make_nv_data.py.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nv_orgs.py" -unattended -nopause -nosplash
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


def main():
    note = " (NV-M1) - Gliederung eigene Ableitung, ungeprueft"
    org("DA_Org_TeamManpads", "DA_Org_Fireteam", "Fliegerfausttrupp", "FlgFstTrp", "AirDefense", "Fireteam",
        units=[("DA_Unit_Leader", "Leader", 1, True), ("DA_Unit_AirDefenseGunner", "AirDefense", 2, False)],
        vehicles=[("DA_Vehicle_Humvee", 1)], service="Army", description="Fliegerfausttrupp: Truppfuehrer und 2 Schuetzen" + note)
    org("DA_Org_ManpadsZg", "DA_Org_Platoon", "Fliegerfaustzug", "FlgFstZg", "AirDefense", "Platoon",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_TeamManpads", 4)], service="Army",
        description="Fliegerfaustzug: Fuehrungstrupp und 4 Trupps" + note)
    org("DA_Org_FlaRakBttr", "DA_Org_Company", "Flugabwehrraketenbatterie (eigenstaendige Systeme)", "FlaRakBttr", "AirDefense",
        "Company", children=[("DA_Org_CommandTeam", 1), ("DA_Org_SAMCommandCrew", 1), ("DA_Org_FlaZg", 2)], service="Army",
        description="Batterie mit Fahrzeugen, die selbst orten und feuern: Fuehrung, Gefechtsstand/Radar, 2 Zuege zu 2 Fahrzeugen" + note)
    org("DA_Org_SAMFireUnit", "DA_Org_Platoon", "Flugabwehrraketen-Feuereinheit (Heer)", "FlaRakFeEh", "AirDefense", "Platoon",
        children=[("DA_Org_SAMCommandCrew", 1), ("DA_Org_SAMLauncherCrew", 3)], service="Army",
        description="Feuereinheit: Feuerleitung mit Radar und 3 abgesetzte Startgeraete" + note)
    org("DA_Org_SAMBttr", "DA_Org_Company", "Flugabwehrraketenbatterie (abgesetzte Startgeraete)", "FlaRakBttrStG", "AirDefense",
        "Company", children=[("DA_Org_CommandTeam", 1), ("DA_Org_SAMFireUnit", 2)], service="Army",
        description="Batterie: Fuehrung und 2 Feuereinheiten (6 Startgeraete)" + note)
    org("DA_Org_FlaBtl", "DA_Org_Battalion", "Flugabwehrbataillon", "FlaBtl", "AirDefense", "Battalion",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_SAMCommandCrew", 1), ("DA_Org_FlaRakBttr", 3), ("DA_Org_ManpadsZg", 1)],
        service="Army", description="Flugabwehrbataillon: Fuehrung, Suchradar, 3 Batterien, Fliegerfaustzug" + note)
    note2 = " (NV-M2) - Gliederung eigene Ableitung, ungeprueft"
    org("DA_Org_LwSAMBtl", "DA_Org_Battalion", "Flugabwehrraketengruppe", "FlaRakGrp", "AirForceAirDefense", "Battalion",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_LwSAMCommandCrew", 1), ("DA_Org_LwSAMSquadron", 3)],
        description="Flugabwehrraketengruppe bzw. -bataillon: Fuehrung, Fruehwarnradar, 3 Staffeln (24 Startgeraete)" + note2)


main()
