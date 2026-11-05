"""Kapitel KA (KA-M8 / C3): Zielvorrang der Flugabwehr in der Hand des Soldaten.

Setzt die neuen Felder `prefer_air_targets` / `air_targets_only` (FMilWeaponStats) an den tragbaren
Flugabwehrwaffen. Bis KA-M8 gab es diesen Vorrang nur fuer Waffenstationen von Fahrzeugen
(`bPreferAir`/`bAirOnly` am Stationsdatensatz, A-M7); die Zielsuche der Soldaten kannte ihn nicht, also nahm
ein Schuetze mit tragbarem Flugabwehr-Flugkoerper die naechste Infanterie ins Visier.

- `DA_Weapon_Manpads` (tragbarer Flugabwehr-Flugkoerper): nur Luftziele. Ein Flugabwehr-Flugkoerper mit
  Infrarotsucher hat gegen Bodenziele nichts zu suchen.
- `DA_Weapon_Shotgun` (Schrotflinte, Drohnenabwehr): Luftziele zuerst, Bodenziele bleiben moeglich - die
  Flinte ist auch eine Nahkampfwaffe.

Idempotent. Die Werte stehen ausserdem in `create_counterdrone_content.py`, damit ein Neuaufbau sie mitbringt.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/set_air_target_flags.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary

FLAGS = {
    "DA_Weapon_Manpads": {"air_targets_only": True, "prefer_air_targets": True},
    "DA_Weapon_Shotgun": {"air_targets_only": False, "prefer_air_targets": True},
}


def log(msg):
    unreal.log("[MilSim] " + msg)


def main():
    for name, values in FLAGS.items():
        path = DATA_ROOT + "/Weapons/" + name
        if not eal.does_asset_exist(path):
            log("FEHLT: " + path + " (create_counterdrone_content.py zuerst ausfuehren)")
            continue
        weapon = eal.load_asset(path)
        stats = weapon.get_editor_property("stats")
        for key, value in values.items():
            stats.set_editor_property(key, value)
        weapon.set_editor_property("stats", stats)
        eal.save_asset(path)
        log("{}: nur Luftziele {}, Luftziele zuerst {}".format(
            name, values["air_targets_only"], values["prefer_air_targets"]))


main()
