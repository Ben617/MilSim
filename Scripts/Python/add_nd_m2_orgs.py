"""Kapitel ND (ND-M2): allgemeine Gliederungen fuer Panzer- und Jaegerbrigade sowie die Luftlandetruppe.

Gezielter Eingriff wie add_recon_uav.py (kein Neulauf aller Gliederungen). Idempotent. Legt an bzw. aktualisiert:
- DA_Org_PzBrig: Stabskompanie, 2 Panzerbataillone, 1 Panzergrenadierbataillon, Aufklaerungs-, Pionierkompanie,
  Flugabwehrbatterie, Artilleriebataillon, Versorgungsbataillon (wie DA_Org_PzGrenBrig, Gewicht bei den Panzern).
- DA_Org_JgBrig: Stabskompanie, 3 Jaegerbataillone, Aufklaerungs-, Pionierkompanie, Artilleriebataillon,
  Versorgungsbataillon.
- Luftlande (Gattung Airborne): DA_Org_FschJgGrp (Fuehrer, MG, Panzerfaust, 5 Schuetzen, ein Transportfahrzeug),
  DA_Org_FschJgZgTrp (Fuehrer, Funker, leichtes Fahrzeug), DA_Org_FschJgZg (Zugtrupp, 3 Gruppen),
  DA_Org_FschJgKp (Kompanietrupp, 3 Zuege, Raketenjagdzug), DA_Org_FschJgRgt (Stabskompanie,
  Stabs- und Versorgungskompanie, 4 Kompanien).
Gliederung und Staerke eigene Ableitung, ungeprueft. Danach import_real_data.py fuer die deutschen Fassungen.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nd_m2_orgs.py" -unattended -nopause -nosplash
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


def regiment_rule():
    # Regiment fuehrt Bataillone bis Gruppen (wie die Brigade); fehlte bisher - die Kompanien des Regiments liessen
    # sich sonst nicht aufstellen (EchelonNotAllowed). Auch in create_organizations_content.py eingetragen.
    path = DATA + "Echelons/DA_Echelon_Regiment"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA + "Echelons/DA_Echelon_Brigade", path)
    echelon = load(path)
    brigade = load(DATA + "Echelons/DA_Echelon_Brigade")
    echelon.set_editor_property("echelon_tag", tag("MilSim.Echelon.Regiment"))
    echelon.set_editor_property("display_name", unreal.Text("Regiment"))
    echelon.set_editor_property("short_name", unreal.Text("Rgt"))
    echelon.set_editor_property("rank", brigade.get_editor_property("rank"))	# zwischen Bataillon und Brigade
    container = unreal.GameplayTagContainer()
    for c in ("Battalion", "Company", "Platoon", "Squad"):
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, tag("MilSim.Echelon." + c))
        if result is not None:
            container = result
    echelon.set_editor_property("allowed_child_echelons", container)
    save(echelon)
    log("Ebenenregel Regiment gesetzt")


def main():
    regiment_rule()
    support = [("DA_Org_AufklKp", 1), ("DA_Org_PiKp", 1), ("DA_Org_FlaBttr", 1), ("DA_Org_ArtBtl", 1), ("DA_Org_VersBtl", 1)]
    org("DA_Org_PzBrig", "DA_Org_PzGrenBrig", "Panzerbrigade", "PzBrig", "Armor", "Brigade",
        children=[("DA_Org_StabsKp", 1), ("DA_Org_PzBtl", 2), ("DA_Org_PzGrenBtl", 1)] + support,
        description="Panzerbrigade: Stabskompanie, zwei Panzer-, ein Panzergrenadierbataillon, Aufklaerung, Pioniere, Flugabwehr, Artillerie, Versorgung (ND-M2).")
    org("DA_Org_JgBrig", "DA_Org_PzGrenBrig", "Jaegerbrigade", "JgBrig", "Infantry", "Brigade",
        children=[("DA_Org_StabsKp", 1), ("DA_Org_JgBtl", 3), ("DA_Org_AufklKp", 1), ("DA_Org_PiKp", 1), ("DA_Org_ArtBtl", 1), ("DA_Org_VersBtl", 1)],
        description="Jaegerbrigade: Stabskompanie, drei Jaegerbataillone, Aufklaerung, Pioniere, Artillerie, Versorgung (ND-M2).")
    # Luftlande: Gruppen fahren ein Transportfahrzeug (DEU: Mungo), Zugtrupps ein leichtes Fahrzeug (DEU: Caracal)
    org("DA_Org_FschJgGrp", "DA_Org_Squad", "Fallschirmjaegergruppe", "FschJgGrp", "Airborne", "Squad", catalog=False,
        units=[("DA_Unit_Leader", "Leader", 1, True), ("DA_Unit_MachineGunner", "MachineGunner", 1, False),
               ("DA_Unit_AntiTank", "AntiTank", 1, False), ("DA_Unit_Rifleman", "Rifleman", 5, False)],
        vehicles=[("DA_Vehicle_Truck", 1)],
        description="Fallschirmjaegergruppe: acht Soldaten mit leichtem Transportfahrzeug (ND-M2).")
    org("DA_Org_FschJgZgTrp", "DA_Org_Fireteam", "Fallschirmjaegerzugtrupp", "FschJgZgTrp", "Airborne", "Fireteam", catalog=False,
        units=[("DA_Unit_Leader", "Leader", 1, True), ("DA_Unit_Radio", "Radio", 1, False)],
        vehicles=[("DA_Vehicle_Jeep", 1)],
        description="Zugfuehrer und Funker im leichten Fahrzeug (ND-M2).")
    org("DA_Org_FschJgZg", "DA_Org_Platoon", "Fallschirmjaegerzug", "FschJgZg", "Airborne", "Platoon",
        children=[("DA_Org_FschJgZgTrp", 1), ("DA_Org_FschJgGrp", 3)],
        description="Fallschirmjaegerzug: Zugtrupp und drei Gruppen (ND-M2).")
    org("DA_Org_FschJgKp", "DA_Org_Company", "Fallschirmjaegerkompanie", "FschJgKp", "Airborne", "Company",
        children=[("DA_Org_CommandTeam", 1), ("DA_Org_FschJgZg", 3), ("DA_Org_RakJgZg", 1)],
        description="Fallschirmjaegerkompanie: Kompanietrupp, drei Zuege, Raketenjagdzug (ND-M2).")
    org("DA_Org_FschJgRgt", "DA_Org_Battalion", "Fallschirmjaegerregiment", "FschJgRgt", "Airborne", "Regiment",
        children=[("DA_Org_StabsKp", 1), ("DA_Org_StVersKp", 1), ("DA_Org_FschJgKp", 4)],
        description="Fallschirmjaegerregiment: Stabskompanie, Stabs- und Versorgungskompanie, vier Kompanien (ND-M2).")


main()
