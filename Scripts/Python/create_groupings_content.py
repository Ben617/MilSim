"""Legt spezialisierte und gemischte Gruppierungen an (Kapitel Ausruestung und Spezialisierung, E-M9; idempotent,
docs/CONCEPT_EQUIPMENT.md §3.8).

Trupps: MG-Trupp (Feuerunterstuetzung), Panzerabwehrtrupp, Scharfschuetzentrupp (Aufklaerung), Pioniertrupp; Moerser- und
Artillerietrupp (aus create_firesupport_content.py) erhalten die Rolle Steilfeuer.
Gemischte Gruppe: Fuehrer + Trupp A (Fuehrer, MG-Schuetze, Panzerabwehrschuetze, Infanterist) + Trupp B (Fuehrer,
Granatpistolenschuetze, Pionier, Infanterist). Zug mit MG-Trupp: drei Gruppen + MG-Trupp.
Doktrinen Angriff (Zug/Kompanie): Feuerunterstuetzung bevorzugt Rolle Feuerunterstuetzung; Steilfeuer, Aufklaerung und
Feuerunterstuetzung gehen nicht mit vor.

Voraussetzung: create_phase1/4/5_content.py, create_specialization_content.py, create_firesupport_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_groupings_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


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


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + path)
    return asset


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def unit(name):
    return load(DATA_ROOT + "/Units/" + name)


def unit_slot(unit_asset, role, count, commander=False):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def child(template, count):
    entry = unreal.MilOrgTemplateChild()
    entry.set_editor_property("template", template)
    entry.set_editor_property("count", count)
    return entry


def template(name, display, echelon_from, slots, children, role=None):
    source = load(DATA_ROOT + "/Organizations/" + echelon_from)
    asset = get_or_create(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
    asset.set_editor_property("echelon", source.get_editor_property("echelon"))
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("units", slots)
    asset.set_editor_property("children", children)
    asset.set_editor_property("vehicles", [])
    asset.set_editor_property("doctrine_role", make_tag(role) if role else unreal.GameplayTag())
    save(asset)
    log("Template {} ({})".format(name, display))
    return asset


def set_role(name, role):
    asset = load(DATA_ROOT + "/Organizations/" + name)
    asset.set_editor_property("doctrine_role", make_tag(role))
    save(asset)
    log("Rolle {}: {}".format(name, role))


def create_templates():
    leader, rifleman = unit("DA_Unit_Leader"), unit("DA_Unit_Rifleman")
    L, R = "MilSim.Role.Leader", "MilSim.Role.Rifleman"
    template("DA_Org_TeamMG", "MG-Trupp", "DA_Org_Fireteam",
             [unit_slot(leader, L, 1, True), unit_slot(unit("DA_Unit_MachineGunner"), "MilSim.Role.MachineGunner", 1),
              unit_slot(rifleman, R, 1)], [], "MilSim.OrgRole.FireSupport")
    template("DA_Org_TeamAT", "Panzerabwehrtrupp", "DA_Org_Fireteam",
             [unit_slot(leader, L, 1, True), unit_slot(unit("DA_Unit_AntiTank"), "MilSim.Role.AntiTank", 2)], [], "MilSim.OrgRole.AntiTank")
    template("DA_Org_TeamSniper", "Scharfschuetzentrupp", "DA_Org_Fireteam",
             [unit_slot(unit("DA_Unit_Sniper"), "MilSim.Role.Sniper", 1, True), unit_slot(unit("DA_Unit_Radio"), "MilSim.Role.Radio", 1)],
             [], "MilSim.OrgRole.Recon")
    template("DA_Org_TeamObserver", "Beobachtungstrupp", "DA_Org_Fireteam",
             [unit_slot(leader, L, 1, True), unit_slot(unit("DA_Unit_Radio"), "MilSim.Role.Radio", 1)], [], "MilSim.OrgRole.Recon")
    template("DA_Org_TeamPioneer", "Pioniertrupp", "DA_Org_Fireteam",
             [unit_slot(leader, L, 1, True), unit_slot(unit("DA_Unit_Pioneer"), "MilSim.Role.Pioneer", 3)], [], "MilSim.OrgRole.Engineer")
    set_role("DA_Org_TeamMortar", "MilSim.OrgRole.IndirectFire")
    set_role("DA_Org_TeamArtillery", "MilSim.OrgRole.IndirectFire")
    team_a = template("DA_Org_FireteamMixedA", "Trupp A (gemischt)", "DA_Org_Fireteam",
                      [unit_slot(leader, L, 1, True), unit_slot(unit("DA_Unit_MachineGunner"), "MilSim.Role.MachineGunner", 1),
                       unit_slot(unit("DA_Unit_AntiTank"), "MilSim.Role.AntiTank", 1), unit_slot(rifleman, R, 1)], [])
    team_b = template("DA_Org_FireteamMixedB", "Trupp B (gemischt)", "DA_Org_Fireteam",
                      [unit_slot(leader, L, 1, True), unit_slot(unit("DA_Unit_Grenadier"), "MilSim.Role.Grenadier", 1),
                       unit_slot(unit("DA_Unit_Pioneer"), "MilSim.Role.Pioneer", 1), unit_slot(rifleman, R, 1)], [])
    template("DA_Org_SquadMixed", "Gruppe (gemischt)", "DA_Org_Squad", [unit_slot(leader, L, 1, True)], [child(team_a, 1), child(team_b, 1)])
    squad = load(DATA_ROOT + "/Organizations/DA_Org_Squad")
    platoon = load(DATA_ROOT + "/Organizations/DA_Org_Platoon")
    template("DA_Org_PlatoonSupport", "Zug mit MG-Trupp", "DA_Org_Platoon", platoon.get_editor_property("units"),
             [child(squad, 3), child(load(DATA_ROOT + "/Organizations/DA_Org_TeamMG"), 1)])
    # Lastfall Combined (E-M10): gemischter Zug mit Spezialisten und Moerser
    O = DATA_ROOT + "/Organizations/"
    template("DA_Org_PlatoonCombined", "Zug (gemischt, mit Moerser)", "DA_Org_Platoon", platoon.get_editor_property("units"),
             [child(load(O + "DA_Org_SquadMixed"), 2), child(squad, 1), child(load(O + "DA_Org_TeamMG"), 1),
              child(load(O + "DA_Org_TeamAT"), 1), child(load(O + "DA_Org_TeamMortar"), 1)])


def configure_doctrines():
    for name in ["DA_Doctrine_Assault_Platoon", "DA_Doctrine_Assault_Company"]:
        doctrine = load(DATA_ROOT + "/Doctrines/" + name)
        tasks = []
        for task in doctrine.get_editor_property("tasks"):
            if task.get_editor_property("role") == unreal.MilTaskRole.SUPPORT_BY_FIRE:
                task.set_editor_property("preferred_roles", make_tags(["MilSim.OrgRole.FireSupport"]))
            else:
                task.set_editor_property("excluded_roles", make_tags(["MilSim.OrgRole.FireSupport", "MilSim.OrgRole.IndirectFire",
                                                                      "MilSim.OrgRole.Recon"]))
            tasks.append(task)  # Elemente sind Kopien: geaendert in eine neue Liste uebernehmen
        doctrine.set_editor_property("tasks", tasks)
        save(doctrine)
        log("Doktrin {}: Rollen fuer Feuerunterstuetzung/Vorgehen".format(name))


def allow_attached_teams():
    # Zug und Kompanie fuehren eigene Trupps (MG-, Moerser-, Panzerabwehrtrupp) neben ihren Gruppen bzw. Zuegen.
    # Hinweis: create_phase1_content.py setzt die Ebenen zurueck - danach dieses Skript erneut ausfuehren.
    for name, child_echelon in [("DA_Echelon_Platoon", "MilSim.Echelon.Squad"), ("DA_Echelon_Company", "MilSim.Echelon.Platoon")]:
        echelon = load(DATA_ROOT + "/Echelons/" + name)
        echelon.set_editor_property("allowed_child_echelons", make_tags([child_echelon, "MilSim.Echelon.Fireteam"]))
        save(echelon)
        log("Ebene {}: Unterverbaende {} und Trupps".format(name, child_echelon))


def main():
    allow_attached_teams()
    create_templates()
    configure_doctrines()
    log("Gruppierungen (E-M9) fertig.")


main()
