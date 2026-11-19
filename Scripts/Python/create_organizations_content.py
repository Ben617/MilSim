"""Gliederungen (Kapitel I): erzeugt bzw. aktualisiert alle Organisations-Templates aus dem Organigramm Scripts/Data/organizations.json
(idempotent). Vorhandene Templates ('existing': true) erhalten nur Katalogfelder (Kurzname, Gattung, Beschreibung, Rolle).

Ausserdem: Ebenenregeln fuer die Gliederungen (Kompanie fuehrt Zuege, Gruppen, Trupps; Bataillon Kompanien bis Trupps; Brigade Bataillone
bis Zuege) und Doktrinen ohne Fuehrung/Unterstuetzung im Manoever (Rollen Support, Logistik, Instandsetzung, Flugabwehr, Steilfeuer).
Schreibt Saved/OrgCatalog.csv (Kurzname, Ebene, Soldaten, Fahrzeuge je Typ).

Voraussetzung: alle bisherigen Inhaltsskripte (zuletzt create_land_content.py).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_organizations_content.py" -unattended -nopause -nosplash
"""

import json
import os
import unreal

DATA_ROOT = "/Game/MilSim/Data"
ORG_FOLDER = DATA_ROOT + "/Organizations"
SOURCE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Data", "organizations.json")
CATALOG_OUT = os.path.join(unreal.Paths.project_saved_dir(), "OrgCatalog.csv")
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


def role_tag(role):
    return make_tag("MilSim.OrgRole." + role) if role else unreal.GameplayTag()


def set_catalog(t, e):
    if "short" in e:
        t.set_editor_property("short_name", e["short"])
    if "branch" in e:
        t.set_editor_property("branch", make_tag("MilSim.Branch." + e["branch"]))
    if "description" in e:
        t.set_editor_property("description", unreal.Text(e["description"]))
    t.set_editor_property("catalog", bool(e.get("catalog", False)))
    t.set_editor_property("catalog_faction", make_tag("MilSim.Faction." + e["faction"]) if e.get("faction") else unreal.GameplayTag())
    if "doctrine_role" in e:
        t.set_editor_property("doctrine_role", role_tag(e["doctrine_role"]))


def build(e, built):
    t = get_or_create(ORG_FOLDER, e["name"], unreal.MilOrgTemplate)
    if not e.get("existing"):
        t.set_editor_property("echelon", make_tag("MilSim.Echelon." + e["echelon"]))
        t.set_editor_property("display_name", unreal.Text(e["display"]))
        units = []
        for u in e.get("units", []):
            slot = unreal.MilOrgTemplateUnitSlot()
            slot.set_editor_property("unit", load(DATA_ROOT + "/Units/" + u["unit"]))
            slot.set_editor_property("role", make_tag("MilSim.Role." + u["role"]))
            slot.set_editor_property("count", u.get("count", 1))
            slot.set_editor_property("is_commander", bool(u.get("commander", False)))
            units.append(slot)
        t.set_editor_property("units", units)
        vehicles = []
        for v in e.get("vehicles", []):
            slot = unreal.MilOrgTemplateVehicleSlot()
            slot.set_editor_property("vehicle", load(DATA_ROOT + "/Vehicles/" + v["vehicle"]))
            slot.set_editor_property("count", v.get("count", 1))
            vehicles.append(slot)
        t.set_editor_property("vehicles", vehicles)
        children = []
        for c in e.get("children", []):
            child = unreal.MilOrgTemplateChild()
            child.set_editor_property("template", built.get(c["template"]) or load(ORG_FOLDER + "/" + c["template"]))
            child.set_editor_property("count", c.get("count", 1))
            child.set_editor_property("doctrine_role", role_tag(c.get("role")))
            children.append(child)
        t.set_editor_property("children", children)
        if "doctrine_role" not in e:
            t.set_editor_property("doctrine_role", unreal.GameplayTag())
    set_catalog(t, e)
    save(t)
    built[e["name"]] = t
    return t


def order(entries):
    # Abhaengigkeiten zuerst (Kinder aus der Datei vor ihren Eltern)
    by_name = {e["name"]: e for e in entries}
    done, result = set(), []

    def visit(name, stack):
        if name in done or name not in by_name:
            return
        if name in stack:
            raise RuntimeError("Zyklus im Organigramm: " + " -> ".join(stack + [name]))
        for c in by_name[name].get("children", []):
            visit(c["template"], stack + [name])
        done.add(name)
        result.append(by_name[name])

    for e in entries:
        visit(e["name"], [])
    return result


def set_echelon_rules():
    rules = {"DA_Echelon_Platoon": ["Squad", "Fireteam"], "DA_Echelon_Company": ["Platoon", "Squad", "Fireteam"],
             "DA_Echelon_Battalion": ["Company", "Platoon", "Squad", "Fireteam"], "DA_Echelon_Brigade": ["Battalion", "Company", "Platoon", "Squad"],
             "DA_Echelon_Regiment": ["Battalion", "Company", "Platoon", "Squad"]}
    for name, children in rules.items():
        echelon = load(DATA_ROOT + "/Echelons/" + name)
        echelon.set_editor_property("allowed_child_echelons", make_tags(["MilSim.Echelon." + c for c in children]))
        save(echelon)


def exclude_support_from_doctrines():
    # Fuehrung, Versorgung, Flugabwehr und Steilfeuer nehmen nicht am Manoever teil (Kompanie bis Brigade)
    excluded = ["MilSim.OrgRole.Support", "MilSim.OrgRole.Logistics", "MilSim.OrgRole.Maintenance", "MilSim.OrgRole.AirDefense",
                "MilSim.OrgRole.IndirectFire"]
    for asset_data in eal.list_assets(DATA_ROOT + "/Doctrines", recursive=False):
        doctrine = eal.load_asset(asset_data)
        if not isinstance(doctrine, unreal.MilDoctrineDefinition):
            continue
        echelons = str(doctrine.get_editor_property("echelons"))
        if not any(level in echelons for level in ("Company", "Battalion", "Brigade")):
            continue
        tasks = []
        for task in doctrine.get_editor_property("tasks"):
            current = task.get_editor_property("excluded_roles")
            for tag in excluded:
                result = unreal.GameplayTagLibrary.add_gameplay_tag(current, make_tag(tag))
                if result is not None:
                    current = result
            task.set_editor_property("excluded_roles", current)
            tasks.append(task)
        doctrine.set_editor_property("tasks", tasks)
        save(doctrine)


def tag_name(tag):
    return str(unreal.GameplayTagLibrary.get_tag_name(tag))


def count(template, memo):
    # Soldaten und Fahrzeuge je Typ rekursiv
    key = template.get_name()
    if key in memo:
        return memo[key]
    soldiers, vehicles = 0, {}
    for slot in template.get_editor_property("units"):
        soldiers += slot.get_editor_property("count")
    for slot in template.get_editor_property("vehicles"):
        name = slot.get_editor_property("vehicle").get_name()
        vehicles[name] = vehicles.get(name, 0) + slot.get_editor_property("count")
    for child in template.get_editor_property("children"):
        s, v = count(child.get_editor_property("template"), memo)
        n = child.get_editor_property("count")
        soldiers += s * n
        for name, k in v.items():
            vehicles[name] = vehicles.get(name, 0) + k * n
    memo[key] = (soldiers, vehicles)
    return memo[key]


def main():
    with open(SOURCE, encoding="utf-8") as f:
        entries = json.load(f)["organizations"]
    set_echelon_rules()
    built = {}
    for e in order(entries):
        build(e, built)
    exclude_support_from_doctrines()
    memo = {}
    with open(CATALOG_OUT, "w", encoding="utf-8") as out:
        out.write("Template;Kurzname;Ebene;Gattung;Katalog;Soldaten;Fahrzeuge\n")
        for e in entries:
            t = built[e["name"]]
            s, v = count(t, memo)
            out.write("{};{};{};{};{};{};{}\n".format(e["name"], t.get_editor_property("short_name"), tag_name(t.get_editor_property("echelon")),
                                                     tag_name(t.get_editor_property("branch")), t.get_editor_property("catalog"), s,
                                                     ", ".join("{} {}".format(k, n) for n, k in sorted(v.items()))))
    # Kraeftekatalog fuer das Menue (I-M5): alle Katalog-Templates nach Fraktion, Gattung, Ebene
    rank = {"Platoon": 0, "Company": 1, "Battalion": 2, "Brigade": 3}
    catalog_entries = [built[e["name"]] for e in entries if e.get("catalog")]
    catalog_entries.sort(key=lambda t: (tag_name(t.get_editor_property("catalog_faction")), tag_name(t.get_editor_property("branch")),
                                        rank.get(tag_name(t.get_editor_property("echelon")).split(".")[-1], 9), t.get_editor_property("short_name")))
    catalog = get_or_create(DATA_ROOT, "DA_ForceCatalog", unreal.MilForceCatalog)
    catalog.set_editor_property("entries", catalog_entries)
    save(catalog)
    log("Gliederungen: {} Eintraege, Katalog {} ({} im Menue)".format(len(entries), CATALOG_OUT, len(catalog_entries)))


main()
