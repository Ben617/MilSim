"""Kapitel NA (NA-M1, 2026-11-24): Nachtsichtgeraete der allgemeinen Soldatenvorlagen.

Alle Soldaten haben als Vorgabe einen Restlichtverstaerker (FMilPerceptionParams::NightDevice). Panzerabwehr,
Lenkflugkoerper und Scharfschuetzen bekommen hier ein Waermebildvisier (Entscheidung 2026-11-24, docs/CONCEPT_NIGHT.md
§8a). Die realen Soldaten erben das ueber import_real_data.py von ihrer Typvorlage (Spalte night_device ueberschreibt).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe D:/MilSimClaude/MilSim.uproject -run=pythonscript -script=D:/MilSimClaude/Scripts/Python/set_night_devices.py -unattended -nopause -nosplash
"""
import unreal

THERMAL = ["DA_Unit_AntiTank", "DA_Unit_ATGM", "DA_Unit_Sniper"]
ROOT = "/Game/MilSim/Data/Units/"

eal = unreal.EditorAssetLibrary
for name in THERMAL:
    asset = eal.load_asset(ROOT + name)
    if asset is None:
        unreal.log_error("[MilSim Night] {} nicht gefunden".format(name))
        continue
    stats = asset.get_editor_property("stats")
    perception = stats.get_editor_property("perception")
    perception.set_editor_property("night_device", unreal.MilNightDevice.THERMAL)
    stats.set_editor_property("perception", perception)
    asset.set_editor_property("stats", stats)
    eal.save_loaded_asset(asset, only_if_is_dirty=False)
    unreal.log("[MilSim Night] {}: Waermebild".format(name))

# NA-M5: Fuehrer, Funker und Schuetzen ohne Zusatzwaffe bekommen eine Leuchtpistole (4 Leuchtkugeln) - die KI schiesst sie nachts auf gehoerte,
# nicht gesehene Gegner. Eine vorhandene Zusatzwaffe bleibt (ein Soldat traegt nur eine).
FLARE_CARRIERS = ["DA_Unit_Leader", "DA_Unit_Radio", "DA_Unit_Rifleman"]
flare = eal.load_asset("/Game/MilSim/Data/Weapons/DA_Weapon_FlarePistol")
for name in FLARE_CARRIERS:
    asset = eal.load_asset(ROOT + name)
    if asset is None or flare is None:
        unreal.log_error("[MilSim Night] {} oder Leuchtpistole nicht gefunden".format(name))
        continue
    current = asset.get_editor_property("secondary_weapon")
    if current is not None and current != flare:
        unreal.log_warning("[MilSim Night] {} hat schon {} - keine Leuchtpistole".format(name, current.get_name()))
        continue
    asset.set_editor_property("secondary_weapon", flare)
    asset.set_editor_property("secondary_ammo", 4)
    eal.save_loaded_asset(asset, only_if_is_dirty=False)
    unreal.log("[MilSim Night] {}: Leuchtpistole".format(name))
