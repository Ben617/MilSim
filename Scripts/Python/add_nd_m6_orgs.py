"""Kapitel ND (ND-M6): allgemeine Gliederungen der Marine.

Idempotent, gezielter Eingriff wie add_nd_m5_orgs.py. Gliederung und Staerke eigene Ableitung, ungeprueft:
- Schiffsbesatzung (Einzelschiff): Kommandant, Rudergaenger, Geschuetzfuehrer an Bord eines Schiffes. Die uebrige
  Mannschaft fuehrt das Seesubsystem nur als Zahl (Ship.Crew am Fahrzeug, Kapitel B). Gattung Flotte (Naval).
- Seebataillon (NavalInfantry): Gruppe (8 Mann, 2 leichte Fahrzeuge), Zug (3 Gruppen), Kompanie (3 Zuege),
  Bataillon (Stabskompanie und 3 Kompanien). Boote der Kuesteneinsatzkompanie noch nicht abgebildet.
- Flottillen (Flotilla, Ebene Regiment) mit je einem Geschwader (Ebene Bataillon): 5 Korvetten bzw. 4 Fregatten -
  stark vereinfacht nach Einsatzflottille 1 (1. Korvettengeschwader) und Einsatzflottille 2 (F125-Geschwader).
Danach import_real_data.py fuer die deutschen Fassungen.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nd_m6_orgs.py" -unattended -nopause -nosplash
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


def org(name, base, display, short, branch, echelon, units=(), vehicles=(), children=(), catalog=True, faction="Blue", description=""):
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


def ship_crew(name, display, short, vehicle):
    # Drei Plaetze an Bord (Kommandant, Rudergaenger, Geschuetzfuehrer) - so viele, wie das Schiff Sitze hat
    org(name, "DA_Org_Fireteam", display, short, "Naval", "Fireteam",
        units=[("DA_Unit_Leader", "Leader", 1, True), ("DA_Unit_Rifleman", "Rifleman", 2, False)],
        vehicles=[(vehicle, 1)],
        description="{} (ND-M6): Fuehrung an Bord; die uebrige Mannschaft fuehrt das Schiff als Zahl.".format(display))


def naval_infantry():
    L, R, M, AT, S = "DA_Unit_Leader", "DA_Unit_Rifleman", "DA_Unit_MachineGunner", "DA_Unit_AntiTank", "DA_Unit_Sniper"
    note = " (ND-M6) - Gliederung eigene Ableitung, ungeprueft"
    org("DA_Org_SeeBtlGrp", "DA_Org_Squad", "Seebataillon-Gruppe", "SeeGrp", "NavalInfantry", "Squad",
        units=[(L, "Leader", 1, True), (M, "MachineGunner", 1, False), (AT, "AntiTank", 1, False), (S, "Sniper", 1, False),
               (R, "Rifleman", 4, False)],
        vehicles=[("DA_Vehicle_Jeep", 2)], description="Seebataillon-Gruppe" + note)
    org("DA_Org_SeeBtlZg", "DA_Org_Platoon", "Seebataillon-Zug", "SeeZg", "NavalInfantry", "Platoon",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_SeeBtlGrp", 3)], description="Seebataillon-Zug" + note)
    org("DA_Org_SeeBtlKp", "DA_Org_Company", "Seebataillon-Kompanie", "SeeKp", "NavalInfantry", "Company",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_SeeBtlZg", 3)], description="Seebataillon-Kompanie" + note)
    org("DA_Org_SeeBtl", "DA_Org_Battalion", "Seebataillon", "SeeBtl", "NavalInfantry", "Battalion",
        children=[("DA_Org_StabsKp", 1), ("DA_Org_SeeBtlKp", 3)], description="Seebataillon" + note)


def flotillas():
    # Flottille (Regiment) -> Geschwader (Ebene Bataillon, wie bei der Marine) -> Einzelschiff. Das Regiment darf
    # keine Trupps fuehren (Ebenenregel); die Geschwader stehen nicht einzeln in der Auswahl (Vorgabe: Flottille).
    note = " (ND-M6) - stark vereinfacht: nur die Kampfschiffe, ohne Tender und Stab"
    org("DA_Org_CorvetteSquadron", "DA_Org_Battalion", "Korvettengeschwader", "KorvGeschw", "Flotilla", "Battalion",
        children=[("DA_Org_CorvetteCrew", 5)], catalog=False, description="Korvettengeschwader: 5 Korvetten" + note)
    org("DA_Org_FrigateSquadron", "DA_Org_Battalion", "Fregattengeschwader", "FregGeschw", "Flotilla", "Battalion",
        children=[("DA_Org_FrigateCrew", 4)], catalog=False, description="Fregattengeschwader: 4 Fregatten" + note)
    org("DA_Org_CorvetteFlotilla", "DA_Org_Battalion", "Korvettenflottille", "KorvFltl", "Flotilla", "Regiment",
        children=[("DA_Org_CorvetteSquadron", 1)], description="Korvettenflottille: ein Geschwader mit 5 Korvetten" + note)
    org("DA_Org_FrigateFlotilla", "DA_Org_Battalion", "Fregattenflottille", "FregFltl", "Flotilla", "Regiment",
        children=[("DA_Org_FrigateSquadron", 1)], description="Fregattenflottille: ein Geschwader mit 4 Fregatten" + note)


def main():
    ship_crew("DA_Org_FrigateCrew", "Fregatte", "Fregatte", "DA_Vehicle_Frigate")
    ship_crew("DA_Org_CorvetteCrew", "Korvette", "Korvette", "DA_Vehicle_Corvette")
    naval_infantry()
    flotillas()


main()
