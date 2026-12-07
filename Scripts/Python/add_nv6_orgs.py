"""Kapitel NV (NV-M6, 2026-12-07): fehlende allgemeine Gliederungen fuer die Staaten.

Idempotent wie add_nv_orgs.py. Gliederung und Staerke eigene Ableitung, ungeprueft:
- DA_Org_LeArtBttr: leichte Artilleriebatterie (Fuehrung, 6 gezogene Geschuetze) fuer die Luftlandetruppe.
- DA_Org_FschJgBtl: Luftlandebataillon (Stabskompanie, 3 Fallschirmjaegerkompanien, Moerserzug).
- DA_Org_FschJgBrig: Luftlandebrigade (Stabskompanie, 3 Luftlandebataillone, Aufklaerungs-, Pionierkompanie,
  leichte Artilleriebatterie, Versorgungsbataillon).
- DA_Org_PzRgt: Panzerregiment nach oestlichem Muster (Stabskompanie, 3 Panzerbataillone, 1 Mot-Schuetzenbataillon,
  Artilleriebataillon, Flugabwehrbatterie, Aufklaerungs-, Pionierkompanie, Versorgungsbataillon).
- DA_Org_KHubZg: Kampfhubschrauberzug (4 Kampfhubschrauber); DA_Org_KHubStaffel: Kampfhubschrauberstaffel (2 Zuege, 8).
Nationale Fassungen entstehen in Data/Real/organizations.csv (Spalte replace, Kapitel NV) aus Scripts/make_nv_data.py.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_nv6_orgs.py" -unattended -nopause -nosplash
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


def org(name, base, display, short, branch, echelon, children, description, service="Army"):
    path = ORGS + name
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(ORGS + base, path)
    t = load(path)
    t.set_editor_property("display_name", unreal.Text(display))
    t.set_editor_property("short_name", short)
    t.set_editor_property("branch", tag("MilSim.Branch." + branch))
    t.set_editor_property("echelon", tag("MilSim.Echelon." + echelon))
    t.set_editor_property("description", unreal.Text(description))
    t.set_editor_property("catalog", True)
    t.set_editor_property("catalog_faction", tag("MilSim.Faction.Blue"))
    t.set_editor_property("service", tag("MilSim.Service." + service))
    t.set_editor_property("air_support_loadout", None)
    t.set_editor_property("units", [])
    t.set_editor_property("vehicles", [])
    cslots = []
    for child, count in children:
        c = unreal.MilOrgTemplateChild()
        c.set_editor_property("template", load(ORGS + child))
        c.set_editor_property("count", count)
        cslots.append(c)
    t.set_editor_property("children", cslots)
    save(t)
    log("Gliederung {} ({})".format(name, display))


def main():
    note = " (NV-M6) - Gliederung eigene Ableitung, ungeprueft"
    org("DA_Org_LeArtBttr", "DA_Org_Company", "Leichte Artilleriebatterie (gezogen)", "leArtBttr", "Artillery", "Company",
        [("DA_Org_CommandTeam", 1), ("DA_Org_GunTowed", 6)], "Leichte Artilleriebatterie: Fuehrung und 6 gezogene Geschuetze" + note)
    org("DA_Org_FschJgBtl", "DA_Org_Battalion", "Luftlandebataillon", "LLBtl", "Airborne", "Battalion",
        [("DA_Org_StabsKp", 1), ("DA_Org_FschJgKp", 3), ("DA_Org_MrsZg", 1)],
        "Luftlandebataillon: Stabskompanie, 3 Fallschirmjaegerkompanien, Moerserzug" + note)
    org("DA_Org_FschJgBrig", "DA_Org_JgBrig", "Luftlandebrigade", "LLBrig", "Airborne", "Brigade",
        [("DA_Org_StabsKp", 1), ("DA_Org_FschJgBtl", 3), ("DA_Org_AufklKp", 1), ("DA_Org_PiKp", 1), ("DA_Org_LeArtBttr", 1),
         ("DA_Org_VersBtl", 1)],
        "Luftlandebrigade: Stabskompanie, 3 Luftlandebataillone, Aufklaerung, Pioniere, leichte Artillerie, Versorgung" + note)
    org("DA_Org_PzRgt", "DA_Org_FschJgRgt", "Panzerregiment", "PzRgt", "Armor", "Regiment",
        [("DA_Org_StabsKp", 1), ("DA_Org_RedPzBtl", 3), ("DA_Org_RedMotSchtzBtl", 1), ("DA_Org_RedArtBtl", 1), ("DA_Org_FlaBttr", 1),
         ("DA_Org_AufklKp", 1), ("DA_Org_PiKp", 1), ("DA_Org_VersBtl", 1)],
        "Panzerregiment (oestliches Muster): Stab, 3 Panzer-, 1 Mot-Schuetzenbataillon, Artillerie, Flugabwehr, Aufklaerung, "
        "Pioniere, Versorgung" + note)
    org("DA_Org_KHubZg", "DA_Org_Platoon", "Kampfhubschrauberzug", "KHubZg", "Aviation", "Platoon",
        [("DA_Org_AttackHeliCrew", 4)], "Kampfhubschrauberzug: 4 Kampfhubschrauber" + note)
    org("DA_Org_KHubStaffel", "DA_Org_Company", "Kampfhubschrauberstaffel", "KHubStff", "Aviation", "Company",
        [("DA_Org_KHubZg", 2)], "Kampfhubschrauberstaffel: 2 Zuege, 8 Kampfhubschrauber" + note)


main()
