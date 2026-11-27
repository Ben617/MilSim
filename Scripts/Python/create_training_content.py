"""Kapitel AU Ausbildung (docs/CONCEPT_TRAINING.md): Ausbildungsstufen Handwerk und Koerper.

- DA_Training_Default: je fuenf Stufen Handwerk (Schiessen, Nachladen, Bauen, Bedienen) und Koerper (Tempo,
  Ausdauer, Erholung, Nahkampf); "Regulaer" (Index 2) = alle Faktoren 1,0. PLATZHALTER-Werte.
- DA_Experience_Default: Treffsicherheit wandert ins Handwerk - Streuung aller Erfahrungsstufen auf 1,0
  (Entscheidung des Benutzers 2026-11-25).
- Ausgangsstufen je Einheitentyp (Vorlagen und reale Soldaten nach Namen): Scharfschuetzen Handwerk Elite und
  Koerper gut; Pioniere, Piloten und Fuehrer Handwerk gut; alle anderen regulaer. Ueberschreiben je Soldat mit
  den Spalten craft_training / physical_training in Data/Real/soldiers.csv (import_real_data.py danach).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_training_content.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# (Tag, Name, Kurz, Schwelle, Streuung, Nachladen, Bauen, Bedienen)
CRAFT = [
    ("CraftUntrained", "Unausgebildet", "U", 0.0, 1.5, 1.4, 0.6, 1.5),
    ("CraftBasic", "Grundausbildung", "B", 10.0, 1.2, 1.15, 0.8, 1.2),
    ("CraftRegular", "Regulär", "R", 30.0, 1.0, 1.0, 1.0, 1.0),
    ("CraftGood", "Gut ausgebildet", "G", 80.0, 0.85, 0.9, 1.2, 0.85),
    ("CraftElite", "Elite", "E", 200.0, 0.7, 0.8, 1.4, 0.7),
]
# (Tag, Name, Kurz, Schwelle, Tempo, Erschoepfung, Erholung, Nahkampf) - Schwelle in Punkten (Kapitel G: 1 Punkt je
# km zu Fuss, erschoepft bis 3) - PLATZHALTER
PHYSICAL = [
    ("PhysicalUntrained", "Untrainiert", "U", 0.0, 0.85, 1.5, 0.7, 0.8),
    ("PhysicalBasic", "Grundfitness", "B", 15.0, 0.93, 1.2, 0.85, 0.9),
    ("PhysicalRegular", "Regulär", "R", 40.0, 1.0, 1.0, 1.0, 1.0),
    ("PhysicalGood", "Gut trainiert", "G", 100.0, 1.05, 0.8, 1.2, 1.1),
    ("PhysicalElite", "Elite", "E", 250.0, 1.1, 0.6, 1.4, 1.25),
]

# Ausgangsstufen nach Namensbestandteilen (Vorlagen und reale Soldaten); erster Treffer gilt
RULES = [
    (("Sniper", "Scharfschuetze", "Snayper"), 4, 3),
    (("Pioneer", "Pionier", "Sapyor", "CombatEngineer"), 3, -1),
    (("Pilot", "Flugzeugfuehrer", "Lyotchik", "LetchikVertolyota"), 3, -1),
    (("Leader", "Fuehrer", "Komandir"), 3, -1),
]


def log(msg):
    unreal.log("[MilSim Training] " + msg)


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def create_training():
    path = DATA_ROOT + "/Experience/DA_Training_Default"
    asset = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(
        "DA_Training_Default", DATA_ROOT + "/Experience", unreal.MilTrainingDefinition, unreal.DataAssetFactory())
    craft = []
    for tag, name, short, threshold, disp, reload, build, handling in CRAFT:
        level = unreal.MilCraftLevel()
        level.set_editor_property("display_name", unreal.Text(name))
        level.set_editor_property("short_name", short)
        level.set_editor_property("threshold", threshold)
        f = unreal.MilCraftFactors()
        f.set_editor_property("dispersion", disp)
        f.set_editor_property("reload", reload)
        f.set_editor_property("build_speed", build)
        f.set_editor_property("handling", handling)
        level.set_editor_property("factors", f)
        craft.append(level)
    physical = []
    for tag, name, short, threshold, speed, gain, recovery, close in PHYSICAL:
        level = unreal.MilPhysicalLevel()
        level.set_editor_property("display_name", unreal.Text(name))
        level.set_editor_property("short_name", short)
        level.set_editor_property("threshold", threshold)
        f = unreal.MilPhysicalFactors()
        f.set_editor_property("speed", speed)
        f.set_editor_property("fatigue_gain", gain)
        f.set_editor_property("recovery", recovery)
        f.set_editor_property("close_combat", close)
        level.set_editor_property("factors", f)
        physical.append(level)
    asset.set_editor_property("craft_levels", craft)
    asset.set_editor_property("physical_levels", physical)
    asset.set_editor_property("default_craft_level", 2)
    asset.set_editor_property("default_physical_level", 2)
    gain = unreal.MilCraftGain()
    gain.set_editor_property("per_shot", 0.02)
    gain.set_editor_property("per_hit", 0.3)
    gain.set_editor_property("per_build_second", 0.02)
    asset.set_editor_property("gain", gain)
    physical_gain = unreal.MilPhysicalGain()
    physical_gain.set_editor_property("per_foot_km", 1.0)
    physical_gain.set_editor_property("fatigue_bonus", 2.0)
    asset.set_editor_property("physical_gain", physical_gain)
    save(asset)
    log("DA_Training_Default: {} Handwerks-, {} Koerperstufen".format(len(craft), len(physical)))


def experience_without_dispersion():
    asset = eal.load_asset(DATA_ROOT + "/Experience/DA_Experience_Default")
    if asset is None:
        raise RuntimeError("DA_Experience_Default fehlt")
    levels = asset.get_editor_property("levels")
    for level in levels:
        f = level.get_editor_property("factors")
        f.set_editor_property("dispersion", 1.0)
        level.set_editor_property("factors", f)
    asset.set_editor_property("levels", levels)
    save(asset)
    log("DA_Experience_Default: Streuung aller Stufen 1,0 (Treffsicherheit jetzt im Handwerk)")


def start_levels():
    changed = 0
    for path in eal.list_assets(DATA_ROOT, recursive=True, include_folder=False):
        asset_data = eal.find_asset_data(path)
        if asset_data.asset_class_path.asset_name != "MilUnitDefinition":
            continue
        name = str(asset_data.asset_name)
        craft, physical = -1, -1
        for keys, c, p in RULES:
            if any(k.lower() in name.lower() for k in keys):
                craft, physical = c, p
                break
        asset = eal.load_asset(path)
        if asset.get_editor_property("start_craft_level") == craft and asset.get_editor_property("start_physical_level") == physical:
            continue
        asset.set_editor_property("start_craft_level", craft)
        asset.set_editor_property("start_physical_level", physical)
        save(asset)
        changed += 1
        log("{}: Handwerk {}, Koerper {}".format(name, craft, physical))
    log("Ausgangsstufen gesetzt: {} Definitionen".format(changed))


create_training()
experience_without_dispersion()
start_levels()
