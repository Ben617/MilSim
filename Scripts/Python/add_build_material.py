"""Baumaterial in die Depots der vorhandenen Karten eintragen (Entscheidung des Benutzers 2026-11-05).

Hintergrund: Baumaterial (MilSim.Supply.BuildMaterial) existiert als Gut vollstaendig - Tag, Definition,
25 kg je Einheit, auf dem Transport-Lkw zugelassen - aber KEIN Szenario legte welches hin. Dadurch blieb
jede Baustelle mit Materialbedarf ewig bei 0 % stehen: Sandsackstellung (4), MG-Stellung (6), Unterstand
am Graben (12), Stacheldraht (2), Panzersperre (10), Barrikade (4), Bunker (40). Ohne Material gingen nur
Schuetzenloch, Graben, Fahrzeugstellung und Hoehle.

Die Sollbeladung des Transport-Lkw ist in create_logistics_content.py erledigt, die Kartenskripte sind
ebenfalls ergaenzt. Dieses Skript ist fuer die BEREITS ANGELEGTEN Karten, die nicht neu erzeugt werden
sollen: es oeffnet jede Karte, ergaenzt bei jedem AMilDepotActor den Startbestand und speichert.

Es ist idempotent und ergaenzt nur: ein schon vorhandener Baumaterial-Eintrag wird nicht angetastet, und
kein anderes Gut und kein anderer Actor wird veraendert.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/add_build_material.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
MATERIAL = "MilSim.Supply.BuildMaterial"

# (Karte, Menge je Depot in Einheiten). 400 Einheiten = 10 t; das reicht fuer zehn Bunker.
MAPS = [
    ("/Game/MilSim/Maps/L_Logistics_Test", 600.0),
    ("/Game/MilSim/Maps/L_Land_Test", 400.0),
]


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def main():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    material = make_tag(MATERIAL)
    touched = 0

    for map_path, amount in MAPS:
        if not eal.does_asset_exist(map_path):
            log("Karte fehlt, uebersprungen: " + map_path)
            continue
        les.load_level(map_path)
        changed = 0
        for actor in eas.get_all_level_actors():
            if not isinstance(actor, unreal.MilDepotActor):
                continue
            stock = list(actor.get_editor_property("start_stock"))
            if any(i.get_editor_property("supply") == material for i in stock):
                log("  {} fuehrt schon Baumaterial".format(actor.get_actor_label()))
                continue
            entry = unreal.MilInventoryItem()
            entry.set_editor_property("supply", material)
            entry.set_editor_property("amount", amount)
            stock.append(entry)
            actor.set_editor_property("start_stock", stock)
            log("  {}: +{:.0f} Einheiten Baumaterial".format(actor.get_actor_label(), amount))
            changed += 1
        if changed > 0:
            les.save_current_level()
            touched += changed
        log("{}: {} Depot(s) geaendert".format(map_path, changed))

    log("Baumaterial eingetragen, {} Depot(s) insgesamt".format(touched))


main()
