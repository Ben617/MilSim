"""Legt die Inhalte des Kapitels Nahkampf und Erfahrung an (idempotent, docs/CONCEPT_CLOSECOMBAT.md).

- Erfahrungsstufen Rekrut, Regulaer, Erfahren, Veteran, Elite mit Faktoren (Benutzer: Spreizung wie vorgeschlagen) und Gewinn
- Taktik Angriff: Phase "Einbruch" mit Handgranaten und Nahkampf (N-M7)
Handgranaten- und Nahkampfwerte stehen in den Projekteinstellungen (UMilSimSettings, PLATZHALTER).

Voraussetzung: create_phase1_content.py, create_tactics_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_closecombat_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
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


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        log("Aktualisiere " + path)
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# (Tag, Name, Kurz, Schwelle, Streuung, Reaktion, Unterdrueckung, Moralverlust, Erkennung, Nahkampf)
LEVELS = [
    # Kapitel AU (2026-11-25): Streuung 1,0 - Treffsicherheit steht jetzt im Handwerk (create_training_content.py)
    ("Recruit", "Rekrut", "R", 0.0, 1.0, 1.5, 1.3, 1.3, 0.9, 0.7),
    ("Regular", "Regulär", "G", 10.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0),
    ("Experienced", "Erfahren", "E", 30.0, 1.0, 0.85, 0.85, 0.85, 1.03, 1.15),
    ("Veteran", "Veteran", "V", 70.0, 1.0, 0.75, 0.7, 0.7, 1.06, 1.3),
    ("Elite", "Elite", "X", 150.0, 1.0, 0.7, 0.6, 0.6, 1.1, 1.5),
]


def create_experience():
    asset = get_or_create(DATA_ROOT + "/Experience", "DA_Experience_Default", unreal.MilExperienceDefinition)
    levels = []
    for tag, name, short, threshold, disp, reaction, supp, morale, detection, close in LEVELS:
        level = unreal.MilExperienceLevel()
        level.set_editor_property("tag", make_tag("MilSim.Experience." + tag))
        level.set_editor_property("display_name", unreal.Text(name))
        level.set_editor_property("short_name", short)
        level.set_editor_property("threshold", threshold)
        factors = unreal.MilExperienceFactors()
        factors.set_editor_property("dispersion", disp)
        factors.set_editor_property("reaction", reaction)
        factors.set_editor_property("suppression", supp)
        factors.set_editor_property("morale_loss", morale)
        factors.set_editor_property("detection", detection)
        factors.set_editor_property("close_combat", close)
        level.set_editor_property("factors", factors)
        levels.append(level)
    asset.set_editor_property("levels", levels)
    asset.set_editor_property("default_level", 1)
    gain = unreal.MilExperienceGain()
    gain.set_editor_property("per_hit", 1.0)
    gain.set_editor_property("per_second_under_fire", 0.1)
    gain.set_editor_property("under_fire_suppression", 0.1)
    gain.set_editor_property("per_engagement", 8.0)
    gain.set_editor_property("per_close_combat_win", 4.0)
    asset.set_editor_property("gain", gain)
    save(asset)


def enable_close_assault():
    # Taktik Angriff: Phase "Einbruch" (Index 2) mit Handgranaten und Nahkampf
    asset = eal.load_asset(DATA_ROOT + "/Tactics/DA_Tactic_Attack")
    if asset is None:
        raise RuntimeError("DA_Tactic_Attack fehlt (zuerst create_tactics_content.py)")
    phases = asset.get_editor_property("phases")
    for p in phases:
        p.set_editor_property("close_assault", str(p.get_editor_property("display_name")) == "Einbruch")
    asset.set_editor_property("phases", phases)
    save(asset)


def main():
    create_experience()
    enable_close_assault()
    log("Nahkampf/Erfahrung-Inhalte fertig.")


main()
